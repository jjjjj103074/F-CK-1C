#include "TestHarness.h"
#include "TestFileUtils.h"

#include "DcsBridge/Internal/EventLog.h"
#include "DcsBridge/Internal/StateCsvWriter.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace
{
constexpr std::size_t kExpectedColumnCount = 84;
constexpr std::chrono::seconds kWriterTimeout(3);
constexpr std::chrono::milliseconds kPollInterval(10);

/// @brief 依指定分隔字元拆解測試文字，回傳欄位陣列。
std::vector<std::string> split(const std::string& text, char separator)
{
	std::vector<std::string> parts;
	std::istringstream input(text);
	std::string part;
	while (std::getline(input, part, separator))
	{
		parts.push_back(part);
	}
	return parts;
}

/// @brief 回傳測試要求的狀態 CSV 欄位名稱及順序。
std::vector<std::string> expected_header()
{
	return split(
	    "sequence,simulation_time_s,"
	    "flight_altitude_asl_m,flight_altitude_agl_m,flight_position_world_z_m,flight_mach,flight_normal_acceleration_g,flight_angle_of_attack_deg,flight_angle_of_slide_deg,flight_atmosphere_temperature_k,flight_indicated_airspeed_mps,flight_vertical_speed_mps,flight_world_yaw_rad,flight_pitch_attitude_rad,flight_roll_attitude_rad,flight_roll_rate_rad_s,flight_pitch_rate_rad_s,flight_yaw_rate_rad_s,"
	    "force_moment_force_x_N,force_moment_force_y_N,force_moment_force_z_N,force_moment_moment_x_N_m,force_moment_moment_y_N_m,force_moment_moment_z_N_m,force_moment_center_of_mass_x_m,force_moment_center_of_mass_y_m,force_moment_center_of_mass_z_m,"
	    "engine_0_switch_on,engine_0_throttle_input_normalized,engine_0_throttle_output_normalized,engine_0_power_readout_normalized,engine_0_thrust_force_N,engine_0_afterburner_ratio_0_1,engine_0_afterburner_lit,engine_0_nozzle_aperture_normalized,"
	    "engine_1_switch_on,engine_1_throttle_input_normalized,engine_1_throttle_output_normalized,engine_1_power_readout_normalized,engine_1_thrust_force_N,engine_1_afterburner_ratio_0_1,engine_1_afterburner_lit,engine_1_nozzle_aperture_normalized,"
	    "controls_pitch_input_normalized,controls_roll_input_normalized,controls_yaw_input_normalized,controls_symmetric_stabilator_position_rad,controls_differential_flaperon_position_rad,controls_rudder_position_rad,controls_flaps_position_normalized,controls_slats_position_normalized,controls_airbrake_position_normalized,"
	    "landing_gear_gear_position_normalized,landing_gear_nose_wheel_steering_normalized,landing_gear_brake_left_normalized,landing_gear_brake_right_normalized,landing_gear_wheel_spin_phase_0_1_0,landing_gear_wheel_spin_phase_0_1_1,landing_gear_wheel_spin_phase_0_1_2,"
	    "suspension_wheel_0_acting_force_x_N,suspension_wheel_0_acting_force_y_N,suspension_wheel_0_acting_force_z_N,suspension_wheel_0_compression_m,suspension_wheel_0_force_magnitude_N,suspension_wheel_0_weight_on_wheel,"
	    "suspension_wheel_1_acting_force_x_N,suspension_wheel_1_acting_force_y_N,suspension_wheel_1_acting_force_z_N,suspension_wheel_1_compression_m,suspension_wheel_1_force_magnitude_N,suspension_wheel_1_weight_on_wheel,"
	    "suspension_wheel_2_acting_force_x_N,suspension_wheel_2_acting_force_y_N,suspension_wheel_2_acting_force_z_N,suspension_wheel_2_compression_m,suspension_wheel_2_force_magnitude_N,suspension_wheel_2_weight_on_wheel,"
	    "suspension_any_weight_on_wheels,suspension_on_ground,fuel_internal_kg,fuel_external_kg,fuel_total_kg,fuel_total_flow_kg_per_s,shake_amplitude_normalized",
	    ',');
}

/// @brief 填入可辨識的飛行及力矩資料，供核對 CSV 欄位位置。
void assign_flight_and_force(Core::FrameOutput& output)
{
	output.flight = { 1, 2, 3, 4, 5, 6, 7, 8, 91, 92, 93, 94, 95, 96, 97, 98 };
	output.force_moment.force_body_n = { 9, 10, 11 };
	output.force_moment.moment_body_nm = { 12, 13, 14 };
	output.force_moment.center_of_mass_body_m = { 15, 16, 17 };
}

/// @brief 填入可辨識的引擎與操縱值，供核對 CSV 欄位位置。
void assign_engines_and_controls(Core::FrameOutput& output)
{
	output.engines[0] = { true, 18, 19, 20, 21, 22, false, 23 };
	output.engines[1] = { false, 24, 25, 26, 27, 28, true, 29 };
	output.controls = { 30, 31, 32, 33, 34, 35, 36, 37, 38 };
}

/// @brief 填入可辨識的起落架、懸吊及燃油值。
void assign_gear_suspension_and_fuel(Core::FrameOutput& output)
{
	output.landing_gear = { 39, 40, 41, 42, { 43, 44, 45 } };
	output.suspension.wheels[0] = { { 46, 47, 48 }, 49, 50, true };
	output.suspension.wheels[1] = { { 51, 52, 53 }, 54, 55, false };
	output.suspension.wheels[2] = { { 56, 57, 58 }, 59, 60, true };
	output.suspension.any_weight_on_wheels = true;
	output.suspension.on_ground = false;
	output.fuel = { 61, 62, 63, 64 };
}

/// @brief 建立各欄位具有可辨識數值的飛行輸出。
Core::FrameOutput numbered_output()
{
	Core::FrameOutput output;
	output.simulation_time_s = 0.125;
	output.availability = { true, true, true, true, true, { true, true, true } };
	assign_flight_and_force(output);
	assign_engines_and_controls(output);
	assign_gear_suspension_and_fuel(output);
	output.shake_amplitude_normalized = 90;
	return output;
}

/// @brief 回傳以可辨識數值組成的預期狀態 CSV 列。
std::vector<std::string> expected_numbered_row()
{
	return split("7,0.125,1,2,3,4,5,6,7,8,91,92,93,94,95,96,97,98,9,10,11,12,13,14,15,16,17,"
	             "True,18,19,20,21,22,False,23,False,24,25,26,27,28,True,29,"
	             "30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,"
	             "46,47,48,49,50,True,51,52,53,54,55,False,56,57,58,59,60,True,"
	             "True,False,61,62,63,64,90",
	             ',');
}

/// @brief 回傳文字中換行字元的數量。
std::size_t line_count(const std::string& text)
{
	return static_cast<std::size_t>(std::count(text.begin(), text.end(), '\n'));
}

/// @brief 等待指定檔案達到要求行數，超時則回傳失敗。
bool wait_for_lines(const std::filesystem::path& path, std::size_t expected)
{
	const auto deadline = std::chrono::steady_clock::now() + kWriterTimeout;
	while (std::chrono::steady_clock::now() < deadline)
	{
		if (line_count(TestFiles::read_text_while_open(path)) >= expected)
		{
			return true;
		}
		std::this_thread::sleep_for(kPollInterval);
	}
	return false;
}

/// @brief 核對狀態 CSV 標題、完整列的欄位內容與欄數。
void test_schema_and_complete_row(Tests::Context& context)
{
	// 核對欄位名稱與順序
	std::string header = DcsBridge::Internal::state_csv_header();
	if (!header.empty() && header.back() == '\n')
	{
		header.pop_back();
	}
	const std::vector<std::string> header_cells = split(header, ',');
	TEST_EXPECT(context, header_cells == expected_header());
	TEST_EXPECT(context, header_cells.size() == kExpectedColumnCount);

	// 核對資料列欄位是否對齊標題
	const DcsBridge::Internal::TelemetryRecord record = { 1, 1, 7, numbered_output() };
	const auto row = DcsBridge::Internal::format_state_csv_row(record);
	TEST_EXPECT(context, row.valid);
	TEST_EXPECT(context, row.size > 0 && row.size <= row.data.size());
	if (!row.valid || row.size == 0 || row.size > row.data.size())
	{
		return;
	}
	std::string text(row.data.data(), row.size - 1);
	const std::vector<std::string> cells = split(text, ',');
	TEST_EXPECT(context, cells == expected_numbered_row());
	TEST_EXPECT(context, cells.size() == header_cells.size());
}

/// @brief 核對不可用欄位的占位符，並確認時間欄位能轉回原數值。
void test_unavailable_fields_and_round_trip(Tests::Context& context)
{
	Core::FrameOutput output;
	output.simulation_time_s = 0.10000000000000002;
	const auto formatted = DcsBridge::Internal::format_state_csv_row({ 1, 1, 0, output });
	TEST_EXPECT(context, formatted.valid);
	TEST_EXPECT(context, formatted.size > 0 && formatted.size <= formatted.data.size());
	if (!formatted.valid || formatted.size == 0 || formatted.size > formatted.data.size())
	{
		return;
	}
	const std::vector<std::string> cells = split(std::string(formatted.data.data(), formatted.size - 1), ',');
	TEST_EXPECT(context, cells.size() == kExpectedColumnCount);
	if (cells.size() != kExpectedColumnCount)
	{
		return;
	}

	// 確認時間欄位保留數值精度
	TEST_EXPECT(context, std::strtod(cells[1].c_str(), nullptr) == output.simulation_time_s);

	// 核對缺值占位及仍可輸出的狀態
	for (std::size_t index = 2; index <= 17; ++index)
	{
		TEST_EXPECT(context, cells[index] == "-");
	}
	TEST_EXPECT(context, cells[18] == "0");
	TEST_EXPECT(context, cells[24] == "-");
	TEST_EXPECT(context, cells[27] == "False");
	for (std::size_t index = 59; index <= 78; ++index)
	{
		TEST_EXPECT(context, cells[index] == "-");
	}
	TEST_EXPECT(context, cells[79] == "0");
}

/// @brief 確認信箱只保留最新發布項目及其序號，並核對下一飛行的發布版本。
void test_latest_only_mailbox(Tests::Context& context)
{
	struct MailboxFixture
	{
		DcsBridge::Internal::LatestTelemetryMailbox mailbox;
		Core::FrameOutput first;
		Core::FrameOutput second;
	};
	const auto fixture = std::make_unique<MailboxFixture>();
	auto& mailbox = fixture->mailbox;
	const auto& first = fixture->first;
	auto& second = fixture->second;

	// 確認較新的發布覆蓋信箱內容
	second.simulation_time_s = 2.0;
	mailbox.publish(1, 1, first);
	mailbox.publish(1, 2, second);
	const auto read = mailbox.wait_until(std::chrono::steady_clock::now() + kWriterTimeout);
	const auto& latest = read.record;
	TEST_EXPECT(context, !read.stopping);
	TEST_EXPECT(context, latest && latest->publish_version == 2);
	TEST_EXPECT(context, latest && latest->sequence == 2);
	TEST_EXPECT(context, latest && latest->output.simulation_time_s == 2.0);
	if (!latest)
	{
		return;
	}

	// 核對資料列保留最新發布的序號
	const auto row = DcsBridge::Internal::format_state_csv_row(*latest);
	TEST_EXPECT(context, row.valid && row.size > 0 && row.size <= row.data.size());
	if (!row.valid || row.size == 0 || row.size > row.data.size())
	{
		return;
	}
	const auto cells = split(std::string(row.data.data(), row.size - 1), ',');
	TEST_EXPECT(context, !cells.empty());
	if (cells.empty())
	{
		return;
	}
	TEST_EXPECT(context, cells[0] == "2");
	TEST_EXPECT(context, !mailbox.take_latest().has_value());

	// 確認新飛行重設資料序號並延續發布版本
	mailbox.publish(2, 0, first);
	const auto next_flight = mailbox.take_latest();
	TEST_EXPECT(context, next_flight && next_flight->publish_version == 3);
	TEST_EXPECT(context, next_flight && next_flight->flight_id == 2);
	TEST_EXPECT(context, next_flight && next_flight->sequence == 0);
}

/// @brief 核對輪替的前次紀錄與新檔內容，並檢查各列序號。
void test_file_lifecycle_and_sequences(Tests::Context& context)
{
	TestFiles::TemporaryDirectory root("csv");
	TEST_EXPECT(context, root.valid());

	const auto log_directory = root.path() / "log";
	std::filesystem::create_directories(log_directory);
	const auto active = log_directory / "fck1c_state.csv";
	const auto old = log_directory / "fck1c_state.csv.old";
	TestFiles::write_text(active, "previous active\n"); // 建立待輪替的狀態檔
	TestFiles::write_text(old, "obsolete old\n");
	DcsBridge::Internal::EventLog event_log(root.path().string().c_str());
	{
		DcsBridge::Internal::StateCsvWriter writer(root.path().string().c_str(), event_log);
		TEST_EXPECT(context, writer.is_ready());
		TEST_EXPECT(context, TestFiles::read_text_while_open(old) == "previous active\n");
		TEST_EXPECT(context, TestFiles::read_text_while_open(active) == DcsBridge::Internal::state_csv_header());

		// 等候每筆資料寫入再發布下一筆
		Core::FrameOutput output;
		writer.publish_start(output);
		TEST_EXPECT(context, wait_for_lines(active, 2));
		output.simulation_time_s = 0.001;
		writer.publish_step(output);
		TEST_EXPECT(context, wait_for_lines(active, 3));
		output.simulation_time_s = 0.002;
		writer.publish_step(output);
		TEST_EXPECT(context, wait_for_lines(active, 4));
		output.simulation_time_s = 0.0;
		writer.publish_start(output);
		TEST_EXPECT(context, wait_for_lines(active, 5));
	}

	// 核對序號遞增並在下次飛行歸零
	const std::vector<std::string> lines = split(TestFiles::read_text_while_open(active), '\n');
	TEST_EXPECT(context, lines.size() == 5);
	if (lines.size() != 5)
	{
		return;
	}
	const char* expected_sequences[] = { "0", "1", "2", "0" };
	for (std::size_t index = 0; index < 4; ++index)
	{
		const auto cells = split(lines[index + 1], ',');
		TEST_EXPECT(context, !cells.empty());
		if (cells.empty())
		{
			return;
		}
		TEST_EXPECT(context, cells[0] == expected_sequences[index]);
	}
	TEST_EXPECT(context, TestFiles::read_text_while_open(old) == "previous active\n");
}

/// @brief 確認輪替失敗會記錄錯誤，排除障礙後下一次開始飛行可重新寫入。
void test_failure_report_and_next_start_retry(Tests::Context& context)
{
	TestFiles::TemporaryDirectory root("csv");
	const auto log_directory = root.path() / "log";
	std::filesystem::create_directories(log_directory);

	// 以目錄占用舊檔路徑觸發輪替錯誤
	const auto blocking_old = log_directory / "fck1c_state.csv.old";
	std::filesystem::create_directory(blocking_old);
	DcsBridge::Internal::EventLog event_log(root.path().string().c_str());
	DcsBridge::Internal::StateCsvWriter writer(root.path().string().c_str(), event_log);
	TEST_EXPECT(context, !writer.is_ready());
	TEST_EXPECT(context, writer.last_error_code() != 0);

	// 核對事件紀錄包含失敗操作與系統錯誤
	const auto event_path = log_directory / "fck1c_efm.log";
	const std::string error = TestFiles::read_text_while_open(event_path);
	TEST_EXPECT(context, error.find("[ERROR] csv operation=remove_old path=") != std::string::npos);
	TEST_EXPECT(context, error.find(" os_error=") != std::string::npos);

	// 確認障礙仍在時重新啟動會再次回報失敗
	Core::FrameOutput output;
	writer.publish_start(output);
	TEST_EXPECT(context, wait_for_lines(event_path, line_count(error) + 1));
	TEST_EXPECT(context, !writer.is_ready());
	TEST_EXPECT(context, writer.last_error_code() != 0);

	// 排除障礙後驗證重新啟動可恢復寫入
	std::filesystem::remove(blocking_old);
	writer.publish_start(output);
	const auto active = log_directory / "fck1c_state.csv";
	TEST_EXPECT(context, wait_for_lines(active, 2));
	TEST_EXPECT(context, writer.is_ready());
	TEST_EXPECT(context, writer.last_error_code() == 0);
}
}

void run_state_csv_writer_tests(Tests::Context& context)
{
	test_schema_and_complete_row(context);
	test_unavailable_fields_and_round_trip(context);
	test_latest_only_mailbox(context);
	test_file_lifecycle_and_sequences(context);
	test_failure_report_and_next_start_retry(context);
}
