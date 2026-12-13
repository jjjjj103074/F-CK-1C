#include "StateCsvWriter.h"

#include "LogFileLifecycle.h"
#include "../../Common/PathUtils.h"

#include <cerrno>
#include <charconv>
#include <cstring>
#include <limits>
#include <share.h>
#include <system_error>

namespace
{
constexpr const char* kStateCsvFileName = "fck1c_state.csv";
constexpr std::chrono::milliseconds kCsvFlushInterval(100);
constexpr size_t kCsvErrorMessageCapacity = 1400;
constexpr size_t kUnsignedIntegerTextCapacity = 32;
constexpr size_t kDoubleTextCapacity = 64;
constexpr int kRoundTripDoubleDigits = std::numeric_limits<double>::max_digits10;

// 狀態欄位的固定順序與物理單位
constexpr const char* kStateCsvHeader = "sequence,simulation_time_s,"
                                        "flight_altitude_asl_m,flight_altitude_agl_m,flight_position_world_z_m,"
                                        "flight_mach,flight_normal_acceleration_g,flight_angle_of_attack_deg,"
                                        "flight_angle_of_slide_deg,flight_atmosphere_temperature_k,"
                                        "flight_indicated_airspeed_mps,flight_vertical_speed_mps,"
                                        "flight_world_yaw_rad,flight_pitch_attitude_rad,flight_roll_attitude_rad,"
                                        "flight_roll_rate_rad_s,flight_pitch_rate_rad_s,flight_yaw_rate_rad_s,"
                                        "force_moment_force_x_N,force_moment_force_y_N,force_moment_force_z_N,"
                                        "force_moment_moment_x_N_m,force_moment_moment_y_N_m,force_moment_moment_z_N_m,"
                                        "force_moment_center_of_mass_x_m,force_moment_center_of_mass_y_m,"
                                        "force_moment_center_of_mass_z_m,"
                                        "engine_0_switch_on,engine_0_throttle_input_normalized,"
                                        "engine_0_throttle_output_normalized,engine_0_power_readout_normalized,"
                                        "engine_0_thrust_force_N,engine_0_afterburner_ratio_0_1,"
                                        "engine_0_afterburner_lit,engine_0_nozzle_aperture_normalized,"
                                        "engine_1_switch_on,engine_1_throttle_input_normalized,"
                                        "engine_1_throttle_output_normalized,engine_1_power_readout_normalized,"
                                        "engine_1_thrust_force_N,engine_1_afterburner_ratio_0_1,"
                                        "engine_1_afterburner_lit,engine_1_nozzle_aperture_normalized,"
                                        "controls_pitch_input_normalized,controls_roll_input_normalized,"
                                        "controls_yaw_input_normalized,controls_symmetric_stabilator_position_rad,"
                                        "controls_differential_flaperon_position_rad,controls_rudder_position_rad,"
                                        "controls_flaps_position_normalized,controls_slats_position_normalized,"
                                        "controls_airbrake_position_normalized,"
                                        "landing_gear_gear_position_normalized,"
                                        "landing_gear_nose_wheel_steering_normalized,"
                                        "landing_gear_brake_left_normalized,landing_gear_brake_right_normalized,"
                                        "landing_gear_wheel_spin_phase_0_1_0,"
                                        "landing_gear_wheel_spin_phase_0_1_1,"
                                        "landing_gear_wheel_spin_phase_0_1_2,"
                                        "suspension_wheel_0_acting_force_x_N,suspension_wheel_0_acting_force_y_N,"
                                        "suspension_wheel_0_acting_force_z_N,suspension_wheel_0_compression_m,"
                                        "suspension_wheel_0_force_magnitude_N,suspension_wheel_0_weight_on_wheel,"
                                        "suspension_wheel_1_acting_force_x_N,suspension_wheel_1_acting_force_y_N,"
                                        "suspension_wheel_1_acting_force_z_N,suspension_wheel_1_compression_m,"
                                        "suspension_wheel_1_force_magnitude_N,suspension_wheel_1_weight_on_wheel,"
                                        "suspension_wheel_2_acting_force_x_N,suspension_wheel_2_acting_force_y_N,"
                                        "suspension_wheel_2_acting_force_z_N,suspension_wheel_2_compression_m,"
                                        "suspension_wheel_2_force_magnitude_N,suspension_wheel_2_weight_on_wheel,"
                                        "suspension_any_weight_on_wheels,suspension_on_ground,"
                                        "fuel_internal_kg,fuel_external_kg,fuel_total_kg,"
                                        "fuel_total_flow_kg_per_s,"
                                        "shake_amplitude_normalized\n";

/// @brief 在固定容量緩衝區逐欄組合狀態 CSV 列。
class CsvRowBuilder final
{
public:
	/// @brief 綁定要填入欄位的 CSV 列緩衝區。
	explicit CsvRowBuilder(DcsBridge::Internal::FormattedStateCsvRow& row)
	    : row_(row)
	{
	}

	/// @brief 將無號整數附加為十進位欄位，格式化或附加失敗時回傳 false。
	bool append_uint64(std::uint64_t value)
	{
		char value_text[kUnsignedIntegerTextCapacity];
		const std::to_chars_result result = std::to_chars(value_text, value_text + sizeof(value_text), value);
		return result.ec == std::errc() && append_cell(value_text, static_cast<size_t>(result.ptr - value_text));
	}

	/// @brief 以可往返轉換的精度附加浮點數，缺漏資料填連字號，失敗時回傳 false。
	bool append_double(double value, bool available = true)
	{
		if (!available)
		{
			return append_text("-");
		}

		// 保留浮點數往返轉換精度
		char value_text[kDoubleTextCapacity];
		const std::to_chars_result result = std::to_chars(value_text,
		                                                  value_text + sizeof(value_text),
		                                                  value,
		                                                  std::chars_format::general,
		                                                  kRoundTripDoubleDigits);
		return result.ec == std::errc() && append_cell(value_text, static_cast<size_t>(result.ptr - value_text));
	}

	/// @brief 依可用狀態附加 True、False 或連字號，空間不足時回傳 false。
	bool append_bool(bool value, bool available = true)
	{
		return available ? append_text(value ? "True" : "False") : append_text("-");
	}

	/// @brief 附加換行並標記資料有效，空間不足時回傳 false。
	bool finish()
	{
		if (row_.size + 2 > row_.data.size())
		{
			return false;
		}
		row_.data[row_.size++] = '\n';
		row_.data[row_.size] = '\0';
		row_.valid = true;
		return true;
	}

private:
	/// @brief 附加以空字元結尾的欄位文字，空間不足時回傳 false。
	bool append_text(const char* value)
	{
		return append_cell(value, strlen(value));
	}

	/// @brief 依指定長度附加欄位，為分隔符號與結尾空字元預留空間。
	bool append_cell(const char* value, size_t length)
	{
		// 欄位與結尾空字元所需空間
		const size_t separator_size = first_cell_ ? 0 : 1;
		if (row_.size + separator_size + length + 1 > row_.data.size())
		{
			return false;
		}

		// 追加分隔符號與欄位內容
		if (!first_cell_)
		{
			row_.data[row_.size++] = ',';
		}
		memcpy(row_.data.data() + row_.size, value, length);
		row_.size += length;
		first_cell_ = false;
		return true;
	}

	DcsBridge::Internal::FormattedStateCsvRow& row_;
	bool first_cell_ = true;
};

/// @brief 依各來源的可用狀態附加飛行狀態欄位，失敗時回傳 false。
bool append_flight(CsvRowBuilder& row, const Core::FrameOutput& output)
{
	const Core::FrameDataAvailability& available = output.availability;
	const Core::FlightOutput& flight = output.flight;
	return row.append_double(flight.altitude_asl_m, available.atmosphere) &&
	       row.append_double(flight.altitude_agl_m, available.atmosphere && available.surface) &&
	       row.append_double(flight.position_world_z_m, available.world_kinematics) &&
	       row.append_double(flight.mach, available.atmosphere && available.world_kinematics) &&
	       row.append_double(flight.normal_acceleration_g, available.body_kinematics) &&
	       row.append_double(flight.angle_of_attack_deg, available.body_kinematics) &&
	       row.append_double(flight.angle_of_slide_deg, available.body_kinematics) &&
	       row.append_double(flight.atmosphere_temperature_k, available.atmosphere) &&
	       row.append_double(flight.indicated_airspeed_mps, available.atmosphere && available.world_kinematics) &&
	       row.append_double(flight.vertical_speed_mps, available.world_kinematics) &&
	       row.append_double(flight.world_yaw_rad, available.body_kinematics) &&
	       row.append_double(flight.pitch_attitude_rad, available.body_kinematics) &&
	       row.append_double(flight.roll_attitude_rad, available.body_kinematics) &&
	       row.append_double(flight.roll_rate_rad_s, available.body_kinematics) &&
	       row.append_double(flight.pitch_rate_rad_s, available.body_kinematics) &&
	       row.append_double(flight.yaw_rate_rad_s, available.body_kinematics);
}

/// @brief 依序附加三軸分量或缺漏標記，失敗時回傳 false。
bool append_vector(CsvRowBuilder& row, const Common::Vec3& value, bool available = true)
{
	return row.append_double(value.x, available) && row.append_double(value.y, available) &&
	       row.append_double(value.z, available);
}

/// @brief 附加機體力、力矩與取決於質量回報的質心欄位，失敗時回傳 false。
bool append_force_moment(CsvRowBuilder& row, const Core::FrameOutput& output)
{
	return append_vector(row, output.force_moment.force_body_n) &&
	       append_vector(row, output.force_moment.moment_body_nm) &&
	       append_vector(row, output.force_moment.center_of_mass_body_m, output.availability.mass);
}

/// @brief 附加單發開關、油門、推力及燃燒指示欄位，失敗時回傳 false。
bool append_engine(CsvRowBuilder& row, const Core::EngineOutput& engine)
{
	return row.append_bool(engine.switch_on) && row.append_double(engine.throttle_input_normalized) &&
	       row.append_double(engine.throttle_output_normalized) && row.append_double(engine.power_readout_normalized) &&
	       row.append_double(engine.thrust_force_n) && row.append_double(engine.afterburner_ratio_0_1) &&
	       row.append_bool(engine.afterburner_lit) && row.append_double(engine.nozzle_aperture_normalized);
}

/// @brief 附加操縱輸入與舵面位置欄位，失敗時回傳 false。
bool append_controls(CsvRowBuilder& row, const Core::ControlOutput& controls)
{
	return row.append_double(controls.pitch_input_normalized) && row.append_double(controls.roll_input_normalized) &&
	       row.append_double(controls.yaw_input_normalized) &&
	       row.append_double(controls.symmetric_stabilator_position_rad) &&
	       row.append_double(controls.differential_flaperon_position_rad) &&
	       row.append_double(controls.rudder_position_rad) && row.append_double(controls.flaps_position_normalized) &&
	       row.append_double(controls.slats_position_normalized) &&
	       row.append_double(controls.airbrake_position_normalized);
}

/// @brief 附加起落架位置、轉向、煞車與輪轉相位欄位，失敗時回傳 false。
bool append_landing_gear(CsvRowBuilder& row, const Core::LandingGearOutput& gear)
{
	return row.append_double(gear.gear_position_normalized) && row.append_double(gear.nose_wheel_steering_normalized) &&
	       row.append_double(gear.brake_left_normalized) && row.append_double(gear.brake_right_normalized) &&
	       row.append_double(gear.wheel_spin_phase_0_1[0]) && row.append_double(gear.wheel_spin_phase_0_1[1]) &&
	       row.append_double(gear.wheel_spin_phase_0_1[2]);
}

/// @brief 依懸吊回報可用狀態附加單輪的受力、行程與輪載欄位，失敗時回傳 false。
bool append_suspension_wheel(CsvRowBuilder& row, const Core::SuspensionWheelOutput& wheel, bool available)
{
	return append_vector(row, wheel.acting_force_body_n, available) &&
	       row.append_double(wheel.compression_m, available) && row.append_double(wheel.force_magnitude_n, available) &&
	       row.append_bool(wheel.weight_on_wheel, available);
}

/// @brief 依各輪回報附加懸吊欄位，任一輪回報可用時填入整體接地狀態。
bool append_suspension(CsvRowBuilder& row, const Core::FrameOutput& output)
{
	const Core::SuspensionOutput& suspension = output.suspension;
	const auto& available = output.availability.suspension;
	const bool any_available = available[0] || available[1] || available[2];
	return append_suspension_wheel(row, suspension.wheels[0], available[0]) &&
	       append_suspension_wheel(row, suspension.wheels[1], available[1]) &&
	       append_suspension_wheel(row, suspension.wheels[2], available[2]) &&
	       row.append_bool(suspension.any_weight_on_wheels, any_available) &&
	       row.append_bool(suspension.on_ground, any_available);
}

/// @brief 附加內外部及總燃油量與燃油流量欄位，失敗時回傳 false。
bool append_fuel(CsvRowBuilder& row, const Core::FuelOutput& fuel)
{
	return row.append_double(fuel.internal_fuel_kg) && row.append_double(fuel.external_fuel_kg) &&
	       row.append_double(fuel.total_fuel_kg) && row.append_double(fuel.total_fuel_flow_kg_s);
}

/// @brief 取得目前的系統錯誤碼，無錯誤碼時回傳一般輸出入錯誤。
int io_error_code()
{
	return errno != 0 ? errno : EIO;
}
}

namespace DcsBridge
{
namespace Internal
{
void LatestTelemetryMailbox::publish(std::uint64_t flight_id, std::uint64_t sequence, const Core::FrameOutput& output)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		pending_ = { next_publish_version_++, flight_id, sequence, output };
	}
	condition_.notify_one();
}

std::optional<TelemetryRecord> LatestTelemetryMailbox::take_latest()
{
	std::lock_guard<std::mutex> lock(mutex_);
	std::optional<TelemetryRecord> result = pending_;
	pending_.reset();
	return result;
}

MailboxRead LatestTelemetryMailbox::wait_until(const std::chrono::steady_clock::time_point& deadline)
{
	std::unique_lock<std::mutex> lock(mutex_);
	const auto ready = [this]()
	{
		return pending_.has_value() || stopping_;
	};

	// 依是否有期限等待信箱
	if (deadline == std::chrono::steady_clock::time_point::max())
	{
		condition_.wait(lock, ready);
	}
	else
	{
		(void)condition_.wait_until(lock, deadline, ready);
	}

	// 取出畫面與停止狀態
	MailboxRead result = { pending_, stopping_ };
	pending_.reset();
	return result;
}

void LatestTelemetryMailbox::stop()
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		stopping_ = true;
	}
	condition_.notify_one();
}

const char* state_csv_header()
{
	return kStateCsvHeader;
}

std::size_t state_csv_header_size()
{
	return strlen(kStateCsvHeader);
}

FormattedStateCsvRow format_state_csv_row(const TelemetryRecord& record)
{
	FormattedStateCsvRow result;
	CsvRowBuilder row(result);
	const Core::FrameOutput& output = record.output;

	// 依固定欄位順序附加畫面資料
	const bool appended = row.append_uint64(record.sequence) && row.append_double(output.simulation_time_s) &&
	                      append_flight(row, output) && append_force_moment(row, output) &&
	                      append_engine(row, output.engines[0]) && append_engine(row, output.engines[1]) &&
	                      append_controls(row, output.controls) && append_landing_gear(row, output.landing_gear) &&
	                      append_suspension(row, output) && append_fuel(row, output.fuel) &&
	                      row.append_double(output.shake_amplitude_normalized);

	// 僅在欄位完整時完成 CSV 列
	if (appended)
	{
		(void)row.finish();
	}
	return result;
}

StateCsvWriter::StateCsvWriter(const char* module_root, EventLog& event_log)
    : event_log_(event_log),
      module_root_(module_root ? module_root : ""),
      last_flush_time_(std::chrono::steady_clock::now())
{
	initialize_execution_file();
	start_worker();
}

StateCsvWriter::~StateCsvWriter()
{
	// 停止接收並等候背景寫入完成
	mailbox_.stop();
	if (worker_.joinable())
	{
		worker_.join();
	}

	// 寫入執行緒結束後釋放輸出檔
	close_file();
}

void StateCsvWriter::publish_start(const Core::FrameOutput& output)
{
	// 新飛行的畫面識別及起始序號
	std::lock_guard<std::mutex> lock(publication_mutex_);
	++current_flight_id_;
	next_sequence_ = 0;
	mailbox_.publish(current_flight_id_, next_sequence_, output);
}

void StateCsvWriter::publish_step(const Core::FrameOutput& output)
{
	std::lock_guard<std::mutex> lock(publication_mutex_);
	++next_sequence_;
	mailbox_.publish(current_flight_id_, next_sequence_, output);
}

bool StateCsvWriter::is_ready() const
{
	return ready_.load();
}

int StateCsvWriter::last_error_code() const
{
	return last_error_code_.load();
}

void StateCsvWriter::initialize_execution_file()
{
	// 狀態 CSV 的輪替與路徑準備
	const LogFilePreparation location = prepare_rotating_log_file(module_root_.c_str(), kStateCsvFileName);
	active_path_ = location.active_path;
	if (!location.ready)
	{
		report_error({ log_file_operation_name(location.failed_operation), location.error_code, std::nullopt, 0 });
		return;
	}
	rotation_complete_ = true;

	// 建立可由其他程序讀取的輸出檔
	file_ = _fsopen(active_path_.c_str(), "wb", _SH_DENYNO);
	if (file_ == nullptr)
	{
		report_error({ "open", io_error_code(), std::nullopt, 0 });
		return;
	}

	// 欄名寫入成功後標記可用
	if (!write_header())
	{
		report_error({ "write_header", io_error_code(), std::nullopt, 0 });
		close_file();
		return;
	}
	header_written_ = true;
	ready_.store(true);
}

void StateCsvWriter::start_worker()
{
	try
	{
		worker_ = std::thread(&StateCsvWriter::worker_loop, this);
	}
	catch (const std::system_error& error)
	{
		const int error_code = error.code().value() != 0 ? error.code().value() : EAGAIN;
		report_error({ "start_worker", error_code, std::nullopt, 0 });
		ready_.store(false);
		close_file();
	}
}

void StateCsvWriter::worker_loop()
{
	while (true)
	{
		// 等候最新畫面或定期清空的期限
		const auto deadline =
		    dirty_ ? last_flush_time_ + kCsvFlushInterval : std::chrono::steady_clock::time_point::max();
		const MailboxRead incoming = mailbox_.wait_until(deadline);
		if (incoming.record)
		{
			process_record(*incoming.record);
		}

		// 到期或停止時清空寫入緩衝區
		flush_if_due(incoming.stopping);
		if (incoming.stopping)
		{
			return;
		}
	}
}

void StateCsvWriter::process_record(const TelemetryRecord& record)
{
	// 略過已停用寫入的飛行
	if (file_ == nullptr && failed_flight_id_ == record.flight_id)
	{
		return;
	}

	// 確保輸出檔可用
	FILE* const file = file_ != nullptr ? file_ : retry_file(record);
	if (file == nullptr)
	{
		return;
	}

	// 依欄位規格組成完整資料列
	const FormattedStateCsvRow row = format_state_csv_row(record);
	if (!row.valid)
	{
		fail_current_flight({ "format_row", EINVAL, record.output.simulation_time_s, record.flight_id });
		return;
	}

	// 寫入 CSV 列並保留清空緩衝區所需的飛行資訊
	if (fwrite(row.data.data(), 1, row.size, file) != row.size)
	{
		fail_current_flight({ "write_row", io_error_code(), record.output.simulation_time_s, record.flight_id });
		return;
	}
	dirty_ = true;
	last_written_record_ = record;
}

FILE* StateCsvWriter::retry_file(const TelemetryRecord& record)
{
	// 補做尚未完成的舊檔輪替
	if (!rotation_complete_)
	{
		const LogFilePreparation location = prepare_rotating_log_file(module_root_.c_str(), kStateCsvFileName);
		active_path_ = location.active_path;
		if (!location.ready)
		{
			fail_current_flight({ log_file_operation_name(location.failed_operation),
			                      location.error_code,
			                      record.output.simulation_time_s,
			                      record.flight_id });
			return nullptr;
		}
		rotation_complete_ = true;
	}

	// 有欄名的檔案從末尾繼續寫入
	file_ = _fsopen(active_path_.c_str(), header_written_ ? "ab" : "wb", _SH_DENYNO);
	if (file_ == nullptr)
	{
		fail_current_flight({ "open", io_error_code(), record.output.simulation_time_s, record.flight_id });
		return nullptr;
	}
	if (!header_written_ && !write_header())
	{
		fail_current_flight({ "write_header", io_error_code(), record.output.simulation_time_s, record.flight_id });
		return nullptr;
	}

	// 恢復可寫狀態
	header_written_ = true;
	failed_flight_id_ = 0;
	last_error_code_.store(0);
	ready_.store(true);
	return file_;
}

bool StateCsvWriter::write_header()
{
	const size_t length = state_csv_header_size();
	return fwrite(state_csv_header(), 1, length, file_) == length && fflush(file_) == 0;
}

void StateCsvWriter::flush_if_due(bool force)
{
	// 確認有待寫資料且已到期
	if (!dirty_ || file_ == nullptr)
	{
		return;
	}
	const auto now = std::chrono::steady_clock::now();
	if (!force && now < last_flush_time_ + kCsvFlushInterval)
	{
		return;
	}

	// 將待寫資料送出並更新清空時間
	if (fflush(file_) != 0)
	{
		fail_current_flight({ "flush",
		                      io_error_code(),
		                      last_written_record_.output.simulation_time_s,
		                      last_written_record_.flight_id });
		return;
	}
	dirty_ = false;
	last_flush_time_ = now;
}

void StateCsvWriter::fail_current_flight(const Failure& failure)
{
	// 停用此飛行的輸出
	failed_flight_id_ = failure.flight_id;
	dirty_ = false;
	ready_.store(false);
	close_file();

	// 記錄停用原因
	report_error(failure);
}

void StateCsvWriter::report_error(const Failure& failure)
{
	last_error_code_.store(failure.error_code);

	// 包含操作及輸出路徑的事件訊息
	char message[kCsvErrorMessageCapacity];
	snprintf(message,
	         sizeof(message),
	         "csv operation=%s path=%s os_error=%d",
	         failure.operation ? failure.operation : "unknown",
	         !active_path_.empty() ? active_path_.c_str() : "<unresolved>",
	         failure.error_code);
	(void)event_log_.write({ EventLevel::Error, failure.simulation_time_s, message });
}

void StateCsvWriter::close_file()
{
	if (file_ != nullptr)
	{
		fclose(file_);
		file_ = nullptr;
	}
}
}
}
