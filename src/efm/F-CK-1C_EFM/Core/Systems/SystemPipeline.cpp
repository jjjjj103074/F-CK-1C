#include "SystemPipeline.h"
#include "SystemExecutionContext.h"
#include "SystemPipelineDataAccess.h"
#include "SystemSchedule.h"
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
namespace Core
{
namespace Systems
{
namespace
{
constexpr int kNoAircraftDataWriter = -1;
constexpr int kExternalAircraftDataWriter = -2;
using Detail::slot;
using Detail::validate_key;
/// @brief 將系統識別碼和錯誤描述組成診斷訊息。
std::string system_error(const std::string& system_id, const std::string& message)
{
	return "System '" + system_id + "': " + message;
}
}
struct DataReadDeclaration
{
	AircraftDataId id;
	std::type_index type;
	std::string name;
	InitialValueRequirement initial;
};
struct DataPublicationDeclaration
{
	AircraftDataId id;
	std::type_index type;
	std::string name;
	std::optional<AircraftDataValue> initial;
};
struct CommandRegistration
{
	CommandId id;
	CommandHandler handler;
};
struct DamageRegistration
{
	DamageArea area;
	DamageHandler handler;
};
struct SystemSetup::State
{
	std::string system_id;
	DebugTelemetrySink* debug_telemetry = nullptr;
	std::vector<DataReadDeclaration> reads;
	std::vector<DataPublicationDeclaration> publications;
	std::vector<CommandRegistration> commands;
	std::vector<DamageRegistration> damage_handlers;
	std::vector<RepairHandler> repair_handlers;
	std::optional<FuelManagementHandlers> fuel_management;
	std::optional<std::uint32_t> update_rate_hz;
	std::optional<SystemScheduledTime> update_period;
};
struct RuntimeSystem
{
	std::uint32_t update_rate_hz = 0;
	double update_dt_s = 0.0;
	std::unique_ptr<System> system;
	std::array<bool, kAircraftDataSlotCount> reads = {};
	std::array<bool, kAircraftDataSlotCount> publications = {};
	SystemSetup::State setup;
};
struct SystemPipeline::Implementation
{
	using Storage = AircraftDataSnapshot::Storage;
	/// @brief 以起始資料及系統目錄建立管線的已提交狀態。
	explicit Implementation(const FlightSetupContext& context, std::vector<SystemEntry> catalog);
	/// @brief 回傳目前已提交的飛機資料快照。
	AircraftDataSnapshot make_snapshot() const;
	/// @brief 以指定儲存內容建立唯讀快照。
	AircraftDataSnapshot make_snapshot(const Storage& storage) const;
	/// @brief 推進所有到期時間批次，成功後提交資料及排程進度。
	AircraftDataSnapshot step(const SystemFrameInput& input);
	/// @brief 以相同快照執行同時到期的各系統，將發布結果併入暫存狀態。
	void run_batch(const ScheduledSystemBatch& batch, Storage& next);
	/// @brief 驗證目錄識別碼並用每個入口的工廠建立系統。
	void create_systems(const FlightSetupContext& context, std::vector<SystemEntry> catalog);
	/// @brief 呼叫各系統的設定介面，收集週期、資料及事件宣告。
	void collect_declarations();
	/// @brief 驗證所有宣告並提交初始資料。
	void validate_and_commit_setup();
	/// @brief 驗證各系統週期，並建立首次到期的排程。
	void validate_timing();
	/// @brief 取得單個系統的頻率或週期並計算秒數步長。
	SystemTiming validate_timing(RuntimeSystem& runtime);
	/// @brief 驗證所有系統的資料發布並配置暫存初值。
	void validate_publications(Storage& initial);
	/// @brief 為指定系統及其索引確認資料發布、寫入權限與初值。
	void validate_publication(Storage& initial, RuntimeSystem& runtime, std::size_t system_index);
	/// @brief 依各系統宣告檢查所有欄位的發布來源與初值。
	void validate_reads(const Storage& initial);
	/// @brief 依指定初始資料核對讀取宣告並授予讀取權限。
	void validate_read(const Storage& initial, RuntimeSystem& runtime, const DataReadDeclaration& declaration);
	/// @brief 驗證所有系統的指令、損傷、修復與燃油管理宣告。
	void validate_handlers();
	/// @brief 登錄具備執行歸屬的指令處理器並拒絕重複識別碼。
	void collect_command_handlers(RuntimeSystem& runtime);
	/// @brief 登錄具備執行歸屬的損傷處理器並拒絕重複區域。
	void collect_damage_handlers(RuntimeSystem& runtime);
	/// @brief 登錄有效的修復處理器，附上其系統執行歸屬。
	void collect_repair_handlers(RuntimeSystem& runtime);
	/// @brief 驗證指定系統是唯一完整的燃油資料擁有者。
	void validate_fuel_management(RuntimeSystem& runtime, std::size_t system_index);
	/// @brief 將本批次暫存發布的資料寫入要提交的儲存區。
	void commit_batch(Storage& next);
	/// @brief 取得唯讀燃油管理介面，未宣告時擲出例外。
	const FuelManagementHandlers& require_fuel_management() const;
	/// @brief 取得可呼叫的燃油管理介面，未宣告時擲出例外。
	FuelManagementHandlers& require_fuel_management();
	/// @brief 從燃油管理介面取得最近的燃油資料並直接提交。
	void commit_current_fuel_data();
	std::vector<RuntimeSystem> systems;
	Storage committed;
	SystemResult pending_result;
	std::array<int, kAircraftDataSlotCount> writers;
	std::map<CommandId, CommandHandler> command_handlers;
	std::map<DamageArea, DamageHandler> damage_handlers;
	std::vector<RepairHandler> repair_handlers;
	std::optional<FuelManagementHandlers> fuel_management;
	SystemSchedule schedule;
	SystemScheduledTime advanced_through = {};
};
SystemSetup::SystemSetup(State& state)
    : state_(&state)
{
}
DebugTelemetrySink& SystemSetup::debug_telemetry()
{
	if (state_->debug_telemetry == nullptr)
	{
		throw std::logic_error("System setup has no debug telemetry dependency.");
	}
	return *state_->debug_telemetry;
}
void SystemSetup::declare_read(const AircraftDataDescriptor& descriptor, InitialValueRequirement initial)
{
	state_->reads.push_back(
	    { descriptor.id, descriptor.type, descriptor.name == nullptr ? "" : descriptor.name, initial });
}
void SystemSetup::declare_publication(const AircraftDataDescriptor& descriptor, const AircraftDataValue* initial)
{
	// 建立發布欄位的資料契約
	DataPublicationDeclaration declaration = { descriptor.id,
		                                       descriptor.type,
		                                       descriptor.name == nullptr ? "" : descriptor.name,
		                                       std::nullopt };

	// 保存提供的初值
	if (initial != nullptr)
	{
		declaration.initial = *initial;
	}
	state_->publications.push_back(std::move(declaration));
}
void SystemSetup::register_command_handler(CommandId id, CommandHandler handler)
{
	state_->commands.push_back({ id, std::move(handler) });
}
void SystemSetup::register_damage_handler(DamageArea area, DamageHandler handler)
{
	state_->damage_handlers.push_back({ area, std::move(handler) });
}
void SystemSetup::register_repair_handler(RepairHandler handler)
{
	state_->repair_handlers.push_back(std::move(handler));
}
void SystemSetup::register_fuel_management(FuelManagementHandlers handlers)
{
	if (state_->fuel_management)
	{
		throw std::logic_error("System registered fuel management more than once.");
	}
	state_->fuel_management = std::move(handlers);
}
void SystemSetup::update_rate_hz(std::uint32_t rate_hz)
{
	// 驗證未重複宣告週期與有效頻率
	if (state_->update_rate_hz || state_->update_period)
	{
		throw std::logic_error("System update rate was declared more than once.");
	}
	if (rate_hz == 0)
	{
		throw std::logic_error("System update rate must be greater than zero.");
	}

	// 儲存週期的頻率表示
	state_->update_rate_hz = rate_hz;
}
void SystemSetup::update_period(SystemScheduledTime period)
{
	// 驗證未重複宣告及正的更新週期
	if (state_->update_rate_hz || state_->update_period)
	{
		throw std::logic_error("System timing was declared more than once.");
	}
	if (period.count() <= 0)
	{
		throw std::logic_error("System update period must be greater than zero.");
	}

	// 儲存週期的時間表示
	state_->update_period = period;
}
SystemPipeline::Implementation::Implementation(const FlightSetupContext& context, std::vector<SystemEntry> catalog)
{
	// 建立外部幀輸入及觀測資料的預設槽位
	writers.fill(kNoAircraftDataWriter);
	const std::size_t frame_input_slot = slot(AircraftDataId::FrameInput);
	writers[frame_input_slot] = kExternalAircraftDataWriter;
	committed.get<FrameInput>() = FrameInput{};
	const std::size_t observation_slot = slot(AircraftDataId::AircraftObservation);
	writers[observation_slot] = kExternalAircraftDataWriter;
	committed.get<AircraftObservation>() = AircraftObservation{};
	const std::size_t flight_control_observation_slot = slot(AircraftDataId::FlightControlObservation);
	writers[flight_control_observation_slot] = kExternalAircraftDataWriter;
	committed.get<FlightControlObservation>() = FlightControlObservation{};

	// 建立系統並收集宣告
	create_systems(context, std::move(catalog));
	collect_declarations();

	// 驗證宣告並提交初始狀態
	validate_and_commit_setup();
}
void SystemPipeline::Implementation::create_systems(const FlightSetupContext& context, std::vector<SystemEntry> catalog)
{
	std::set<std::string> ids;
	systems.reserve(catalog.size());
	for (SystemEntry& entry : catalog)
	{
		// 拒絕空白或重複的系統識別碼
		if (entry.id.empty() || !ids.insert(entry.id).second)
		{
			throw std::logic_error("System catalog contains an invalid or duplicate ID.");
		}

		// 呼叫工廠並附上系統錯誤歸屬
		std::unique_ptr<System> instance =
		    Detail::invoke_system_action(entry.id,
		                                 Detail::kSystemCreateOperation,
		                                 [&entry, &context]()
		                                 {
			                                 if (!entry.factory)
				                                 throw std::logic_error("factory is not registered.");
			                                 std::unique_ptr<System> created = entry.factory(context);
			                                 if (!created)
				                                 throw std::logic_error("factory returned no System.");
			                                 return created;
		                                 });

		// 登錄系統實例及其建置狀態
		systems.push_back(
		    { 0, 0.0, std::move(instance), {}, {}, SystemSetup::State{ entry.id, &context.debug_telemetry } });
	}
}
void SystemPipeline::Implementation::collect_declarations()
{
	for (RuntimeSystem& runtime : systems)
	{
		SystemSetup setup(runtime.setup);
		Detail::invoke_system_action(runtime.setup.system_id,
		                             Detail::kSystemSetupOperation,
		                             [&runtime, &setup]()
		                             {
			                             runtime.system->setup(setup);
		                             });
	}
}

void SystemPipeline::Implementation::validate_and_commit_setup()
{
	// 驗證啟動宣告並建立暫存初值
	Storage initial = committed;
	validate_timing();
	validate_publications(initial);
	validate_reads(initial);
	validate_handlers();

	// 驗證成功後提交初值
	committed = std::move(initial);
}

void SystemPipeline::Implementation::validate_timing()
{
	// 驗證各系統提供的週期
	std::vector<SystemTiming> timings;
	timings.reserve(systems.size());
	for (RuntimeSystem& runtime : systems)
	{
		timings.push_back(Detail::invoke_system_action(runtime.setup.system_id,
		                                               Detail::kSystemSetupOperation,
		                                               [this, &runtime]()
		                                               {
			                                               return validate_timing(runtime);
		                                               }));
	}

	// 排入每個系統的首次更新
	schedule.initialize(timings);
}

SystemTiming SystemPipeline::Implementation::validate_timing(RuntimeSystem& runtime)
{
	// 確認系統已宣告週期
	if (!runtime.setup.update_rate_hz && !runtime.setup.update_period)
	{
		throw std::logic_error("update rate was not declared.");
	}

	// 依宣告方式換算每步秒數
	if (runtime.setup.update_rate_hz)
	{
		runtime.update_rate_hz = *runtime.setup.update_rate_hz;
		runtime.update_dt_s = 1.0 / static_cast<double>(runtime.update_rate_hz);
		return { runtime.update_rate_hz, {} };
	}
	const SystemScheduledTime period = *runtime.setup.update_period;
	runtime.update_dt_s = std::chrono::duration<double>(period).count();
	return { 0, period };
}

void SystemPipeline::Implementation::validate_publications(Storage& initial)
{
	for (std::size_t index = 0; index < systems.size(); ++index)
	{
		RuntimeSystem& runtime = systems[index];
		Detail::invoke_system_action(runtime.setup.system_id,
		                             Detail::kSystemSetupOperation,
		                             [this, &initial, &runtime, index]()
		                             {
			                             validate_publication(initial, runtime, index);
		                             });
	}
}

void SystemPipeline::Implementation::validate_publication(Storage& initial,
                                                          RuntimeSystem& runtime,
                                                          std::size_t system_index)
{
	for (const DataPublicationDeclaration& declaration : runtime.setup.publications)
	{
		// 驗證資料鍵與唯一發布來源
		validate_key({ declaration.id, declaration.type, declaration.name.c_str() });
		const std::size_t data_slot = slot(declaration.id);
		if (writers[data_slot] != kNoAircraftDataWriter)
		{
			throw std::logic_error("AircraftData key has more than one publisher: " + declaration.name);
		}

		// 登錄可發布的槽位並套用初值
		writers[data_slot] = static_cast<int>(system_index);
		runtime.publications[data_slot] = true;
		initial.initialize(data_slot, declaration.initial);
	}
}

void SystemPipeline::Implementation::validate_reads(const Storage& initial)
{
	for (RuntimeSystem& runtime : systems)
	{
		Detail::invoke_system_action(runtime.setup.system_id,
		                             Detail::kSystemSetupOperation,
		                             [this, &initial, &runtime]()
		                             {
			                             for (const DataReadDeclaration& declaration : runtime.setup.reads)
				                             validate_read(initial, runtime, declaration);
		                             });
	}
}

void SystemPipeline::Implementation::validate_read(const Storage& initial,
                                                   RuntimeSystem& runtime,
                                                   const DataReadDeclaration& declaration)
{
	// 驗證資料鍵、發布來源及必填初值
	validate_key({ declaration.id, declaration.type, declaration.name.c_str() });
	const std::size_t data_slot = slot(declaration.id);
	if (writers[data_slot] == kNoAircraftDataWriter)
	{
		throw std::logic_error(
		    system_error(runtime.setup.system_id, "missing AircraftData provider: " + declaration.name));
	}
	if (declaration.initial == InitialValueRequirement::Required && !initial.has(data_slot))
	{
		throw std::logic_error(
		    system_error(runtime.setup.system_id, "required AircraftData has no initial value: " + declaration.name));
	}

	// 授予該系統讀取權限
	runtime.reads[data_slot] = true;
}

void SystemPipeline::Implementation::validate_handlers()
{
	for (std::size_t index = 0; index < systems.size(); ++index)
	{
		RuntimeSystem& runtime = systems[index];
		Detail::invoke_system_action(runtime.setup.system_id,
		                             Detail::kSystemSetupOperation,
		                             [this, &runtime, index]()
		                             {
			                             collect_command_handlers(runtime);
			                             collect_damage_handlers(runtime);
			                             collect_repair_handlers(runtime);
			                             validate_fuel_management(runtime, index);
		                             });
	}
}

void SystemPipeline::Implementation::collect_command_handlers(RuntimeSystem& runtime)
{
	for (CommandRegistration& registration : runtime.setup.commands)
	{
		if (!registration.handler || !command_handlers
		                                  .emplace(registration.id,
		                                           Detail::with_system_context(runtime.setup.system_id,
		                                                                       Detail::kCommandOperation,
		                                                                       std::move(registration.handler)))
		                                  .second)
		{
			throw std::logic_error("Command ID has more than one or no handler.");
		}
	}
}

void SystemPipeline::Implementation::collect_damage_handlers(RuntimeSystem& runtime)
{
	for (DamageRegistration& registration : runtime.setup.damage_handlers)
	{
		if (!registration.handler || !damage_handlers
		                                  .emplace(registration.area,
		                                           Detail::with_system_context(runtime.setup.system_id,
		                                                                       Detail::kDamageOperation,
		                                                                       std::move(registration.handler)))
		                                  .second)
		{
			throw std::logic_error("Damage area has more than one or no owner.");
		}
	}
}

void SystemPipeline::Implementation::collect_repair_handlers(RuntimeSystem& runtime)
{
	for (RepairHandler& handler : runtime.setup.repair_handlers)
	{
		if (!handler)
		{
			throw std::logic_error("Repair handler is empty.");
		}
		repair_handlers.push_back(
		    Detail::with_system_context(runtime.setup.system_id, Detail::kRepairOperation, std::move(handler)));
	}
}

void SystemPipeline::Implementation::validate_fuel_management(RuntimeSystem& runtime, std::size_t system_index)
{
	if (!runtime.setup.fuel_management)
	{
		return;
	}

	// 驗證宣告者擁有燃油資料並提供完整操作
	FuelManagementHandlers& handlers = *runtime.setup.fuel_management;
	const bool complete = handlers.read && handlers.current_data && handlers.set_internal && handlers.set_external &&
	                      handlers.begin_frame;
	const int fuel_writer = writers[slot(AircraftDataId::FuelData)];
	if (!complete || fuel_management || fuel_writer != static_cast<int>(system_index))
	{
		throw std::logic_error("Fuel management requires one complete FuelData owner.");
	}

	// 保留燃油管理操作的執行歸屬
	fuel_management = Detail::with_system_context(runtime.setup.system_id, std::move(handlers));
}
AircraftDataSnapshot SystemPipeline::Implementation::make_snapshot() const
{
	return AircraftDataSnapshot(committed);
}
AircraftDataSnapshot SystemPipeline::Implementation::make_snapshot(const Storage& storage) const
{
	return AircraftDataSnapshot(storage);
}
AircraftDataSnapshot SystemPipeline::Implementation::step(const SystemFrameInput& input)
{
	// 拒絕早於已提交狀態的更新時間
	if (input.target_time < advanced_through)
	{
		throw std::logic_error("SystemPipeline target time must be monotonic.");
	}

	// 載入外部幀輸入及觀測資料
	Storage next = committed;
	next.get<FrameInput>() = input.frame;
	next.get<AircraftObservation>() = input.observation;
	next.get<FlightControlObservation>() = make_flight_control_observation(input.observation,
	                                                                       input.frame.cockpit.pressure_altitude,
	                                                                       input.frame.cockpit.magnetic_heading);

	// 依到期順序執行所有待更新批次
	SystemSchedule next_schedule = schedule;
	while (next_schedule.has_due(input.target_time))
	{
		const ScheduledSystemBatch batch = next_schedule.next_due();
		run_batch(batch, next);
		next_schedule.complete_next_due();
	}

	// 提交完成的資料、排程與模擬時間
	committed = std::move(next);
	schedule = std::move(next_schedule);
	advanced_through = input.target_time;
	return make_snapshot();
}

void SystemPipeline::Implementation::run_batch(const ScheduledSystemBatch& batch, Storage& next)
{
	// 建立同批系統共用的唯讀快照並清除暫存
	const AircraftDataSnapshot input = make_snapshot(next);
	pending_result.clear();

	// 依派發順序執行各系統並暫存發布結果
	for (const std::size_t index : batch.system_indices)
	{
		RuntimeSystem& runtime = systems[index];
		const AircraftDataView aircraft(input, runtime.reads);
		pending_result.activate_publications(runtime.publications);
		const SystemStepContext context = { batch.scheduled_time, runtime.update_dt_s };
		Detail::invoke_system_action(runtime.setup.system_id,
		                             Detail::kSystemStepOperation,
		                             [&runtime, &context, &aircraft, this]()
		                             {
			                             runtime.system->step(context, aircraft, pending_result);
		                             });
	}

	// 全批完成後匯入暫存發布資料
	commit_batch(next);
}

void SystemPipeline::Implementation::commit_batch(Storage& next)
{
	pending_result.pending_.commit_to(next);
}

SystemPipeline::SystemPipeline(const FlightSetupContext& setup)
    : SystemPipeline(setup, load_generated_system_catalog())
{
}
SystemPipeline::SystemPipeline(const FlightSetupContext& setup, std::vector<SystemEntry> catalog)
    : implementation_(std::make_unique<Implementation>(setup, std::move(catalog)))
{
}
SystemPipeline::~SystemPipeline() = default;
AircraftDataSnapshot SystemPipeline::snapshot() const
{
	return implementation_->make_snapshot();
}
AircraftDataSnapshot SystemPipeline::step(const SystemFrameInput& input)
{
	return implementation_->step(input);
}
DispatchResult SystemPipeline::send(const Command& command)
{
	const auto handler = implementation_->command_handlers.find(command.id);
	if (handler == implementation_->command_handlers.end())
	{
		return DispatchResult::Unhandled;
	}
	handler->second({ implementation_->advanced_through }, command);
	return DispatchResult::Handled;
}
DispatchResult SystemPipeline::apply(const DamageEvent& event)
{
	const auto handler = implementation_->damage_handlers.find(event.area);
	if (handler == implementation_->damage_handlers.end())
	{
		return DispatchResult::Unhandled;
	}
	handler->second({ implementation_->advanced_through }, event);
	return DispatchResult::Handled;
}
std::size_t SystemPipeline::apply(const RepairEvent& event)
{
	for (const RepairHandler& handler : implementation_->repair_handlers)
	{
		handler({ implementation_->advanced_through }, event);
	}
	return implementation_->repair_handlers.size();
}
const FuelManagementHandlers& SystemPipeline::Implementation::require_fuel_management() const
{
	if (!fuel_management)
	{
		throw std::logic_error("SystemPipeline has no fuel management owner.");
	}
	return *fuel_management;
}
FuelManagementHandlers& SystemPipeline::Implementation::require_fuel_management()
{
	if (!fuel_management)
	{
		throw std::logic_error("SystemPipeline has no fuel management owner.");
	}
	return *fuel_management;
}

void SystemPipeline::Implementation::commit_current_fuel_data()
{
	committed.get<FuelData>() = require_fuel_management().current_data();
}

FlightFuelState SystemPipeline::fuel_state() const
{
	return implementation_->require_fuel_management().read();
}

void SystemPipeline::set_internal_fuel(double fuel_kg)
{
	implementation_->require_fuel_management().set_internal(fuel_kg);
	implementation_->commit_current_fuel_data();
}

void SystemPipeline::set_external_fuel(const ExternalFuelInput& fuel)
{
	implementation_->require_fuel_management().set_external(fuel);
	implementation_->commit_current_fuel_data();
}

void SystemPipeline::begin_fuel_frame(bool suppress_consumption)
{
	implementation_->require_fuel_management().begin_frame(suppress_consumption);
	implementation_->commit_current_fuel_data();
}

std::size_t SystemPipeline::system_count() const
{
	return implementation_->systems.size();
}

SystemScheduledTime SystemPipeline::advanced_through() const
{
	return implementation_->advanced_through;
}
}
}
