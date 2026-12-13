#include "TestFileUtils.h"
#include "TestHarness.h"

#include "../F-CK-1C_EFM/Common/Configuration/Configuration.h"
#include "../F-CK-1C_EFM/Core/Systems/DigitalFlightControlComputer/Database/ControlLawData/Configuration.h"
#include "../F-CK-1C_EFM/DcsBridge/Internal/BridgeContext.h"
#include "../F-CK-1C_EFM/DcsBridge/Internal/DebugTelemetry/DebugIndicatorCommandHandler.h"
#include "../F-CK-1C_EFM/DcsIds/CustomCommands.g.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <exception>
#include <filesystem>
#include <future>
#include <string>
#include <thread>
#include <vector>

namespace
{
constexpr std::size_t kConcurrentCallbackCount = 8;
constexpr int kCoreActionsPerCallback = 100;
constexpr double kPreparedStepS = 0.006;
constexpr double kPreparedAltitudeAslM = 1234.0;
constexpr double kPreparedTemperatureK = 275.0;
constexpr double kPreparedSpeedOfSoundMps = 340.0;
constexpr double kPreparedDensityKgM3 = 1.2;
constexpr double kPreparedPressurePa = 101325.0;
constexpr double kPreviousFlightAltitudeAslM = 999.0;
constexpr double kFirstQueuedMassKg = 1.25;
constexpr double kSecondQueuedMassKg = 2.5;
constexpr auto kInputConcurrencyTimeout = std::chrono::seconds(1);
constexpr const char* kRepeatedStartWarning = "lifecycle_warning=repeated_start_without_release";
std::atomic<int> g_cockpit_api_requests = 0;

struct BridgeTestConfiguration
{
	double value = 0.0;
};

/// @brief 解析測試組態的數值欄位並寫入結果。
void read_configuration(const Configuration::Value& root, BridgeTestConfiguration& result)
{
	root.object({ "value" });
	result.value = root.member("value").number();
}

/// @brief 以參數名稱字串作為測試用控制代碼。
void* get_parameter_handle(const char* name)
{
	return const_cast<char*>(name);
}

/// @brief 忽略測試 API 收到的字串寫入。
void update_string(void*, const char*)
{
}

/// @brief 忽略測試 API 收到的數值寫入。
void update_number(void*, double)
{
}

/// @brief 令測試 API 的數值讀取成功，並寫入零。
bool read_number(const void*, double& value, bool)
{
	value = 0.0;
	return true;
}

/// @brief 固定回報字串讀取成功，維持呼叫端緩衝區原值。
bool read_string(const void*, char*, unsigned)
{
	return true;
}

/// @brief 使測試 API 的所有參數比較回傳零。
int compare_parameters(void*, void*)
{
	return 0;
}

/// @brief 回傳測試座艙 API，並累計 API 被要求的次數。
cockpit_param_api provide_cockpit_api()
{
	++g_cockpit_api_requests;
	return { get_parameter_handle, update_string, update_number, read_number, read_string, compare_parameters };
}

/// @brief 在指定暫存模組建立 FM 設定及控制律資料，回傳組態檔路徑。
std::string create_config_path(const std::filesystem::path& module_root)
{
	const std::filesystem::path fm_directory = module_root / "FM";
	std::filesystem::create_directories(fm_directory);

	// 準備飛行啟動需要的控制律設定
	std::filesystem::create_directories(fm_directory / "DFLCC");
	std::filesystem::copy_file("FM/DFLCC/ControlLaws.jsonc",
	                           fm_directory / "DFLCC" / "ControlLaws.jsonc",
	                           std::filesystem::copy_options::overwrite_existing);

	// 建立供橋接回呼定位模組的設定檔
	const std::filesystem::path config_path = fm_directory / "config.lua";
	TestFiles::write_text(config_path, "-- bridge context test\n");
	return config_path.string();
}

/// @brief 建立使用測試座艙 API 的橋接環境。
DcsBridge::Internal::BridgeContextEnvironment make_environment()
{
	static const int module_address_anchor = 0;
	return { provide_cockpit_api,
		     [](Core::DebugTelemetrySink& debug_telemetry)
		     {
		         return std::make_unique<Core::Fck1cEfm>(debug_telemetry);
		     },
		     &module_address_anchor };
}

/// @brief 依指定海拔建立可發布的大氣回饋。
Core::AtmosphereInput make_prepared_atmosphere(double altitude_asl_m)
{
	return { altitude_asl_m,       kPreparedTemperatureK, kPreparedSpeedOfSoundMps,
		     kPreparedDensityKgM3, kPreparedPressurePa,   {} };
}

/// @brief 依指定模式啟動測試橋接內容。
void start_flight(DcsBridge::Internal::BridgeContext& context, Core::StartMode mode)
{
	const Core::FrameOutput output = context.start_flight(mode);
	context.event_reporter().log_start(mode, output.simulation_time_s);
}

/// @brief 在執行鎖內釋放核心並重設橋接端的飛行資料。
void release_flight(DcsBridge::Internal::BridgeContext& context)
{
	const std::lock_guard<std::mutex> lock(context.execution_mutex());
	const auto output = context.output_store().read();

	// 依最後模擬時刻結束除錯輸出
	context.debug_indicator_exporter().release_flight();
	context.debug_csv_writer().release_flight(output ? output->simulation_time_s : 0.0);

	// 釋放核心並重設橋接的逐幀資料
	context.core().release();
	context.debug_telemetry_hub().release_flight();
	context.input_collector().reset();
	context.output_store().mark_released();
}

/// @brief 確認模組路徑設定完整保留長組態路徑及其模組根目錄。
void test_module_paths_preserve_long_config_paths(Tests::Context& tests)
{
	const std::string root = "C:\\" + std::string(1200, 'x');
	const std::string config_path = root + "\\FM\\config.lua";
	DcsBridge::ModulePaths paths = { "", "", false };
	DcsBridge::configure_module_paths(paths, { config_path.c_str(), nullptr });
	TEST_EXPECT(tests, paths.initialized);
	TEST_EXPECT(tests, paths.mod_root_path == root);
	TEST_EXPECT(tests, paths.fm_config_path == config_path);
}

/// @brief 確認第一次回呼的組態決定共用內容，後續回呼不重新取得座艙 API。
void test_first_callback_initializes_once(Tests::Context& tests)
{
	TestFiles::TemporaryDirectory first_root("bc1");
	TestFiles::TemporaryDirectory second_root("bc2");
	TEST_EXPECT(tests, first_root.valid());
	TEST_EXPECT(tests, second_root.valid());
	const std::string first_config = create_config_path(first_root.path());
	const std::string second_config = create_config_path(second_root.path());
	g_cockpit_api_requests.store(0);
	DcsBridge::Internal::BridgeContextOwner owner(make_environment());
	DcsBridge::Internal::BridgeContext& first = owner.get(first_config.c_str());
	DcsBridge::Internal::BridgeContext& second = owner.get(second_config.c_str());
	TEST_EXPECT(tests, &first == &second);
	TEST_EXPECT(tests, g_cockpit_api_requests.load() == 1);
	TEST_EXPECT(tests, std::filesystem::path(first.module_paths().mod_root_path) == first_root.path());
}

/// @brief 確認開始飛行前已備妥事件紀錄及狀態 CSV，且尚無飛行輸出。
void test_files_ready_before_flight(Tests::Context& tests)
{
	TestFiles::TemporaryDirectory root("bci");
	TEST_EXPECT(tests, root.valid());
	const std::string config_path = create_config_path(root.path());
	DcsBridge::Internal::BridgeContextOwner owner(make_environment());
	DcsBridge::Internal::BridgeContext& context = owner.get(config_path.c_str());
	const std::filesystem::path log_path = root.path() / "log" / "fck1c_efm.log";
	const std::filesystem::path csv_path = root.path() / "log" / "fck1c_state.csv";
	const std::filesystem::path debug_path = root.path() / "log" / "debug.csv";
	TEST_EXPECT(tests, context.event_log().is_open());
	TEST_EXPECT(tests, context.state_csv_writer().is_ready());
	TEST_EXPECT(tests, std::filesystem::exists(log_path));
	TEST_EXPECT(tests, std::filesystem::exists(csv_path));
	TEST_EXPECT(tests, !std::filesystem::exists(debug_path));
	TEST_EXPECT(tests, !context.output_store().read().has_value());
	TEST_EXPECT(tests, TestFiles::read_text_while_open(csv_path) == DcsBridge::Internal::state_csv_header());
}

/// @brief 確認開始飛行後除錯 CSV 與顯示器可使用同一組核心遙測通道。
void test_debug_tools_share_core_channels(Tests::Context& tests)
{
	TestFiles::TemporaryDirectory root("bcd");
	TEST_EXPECT(tests, root.valid());
	const std::string config_path = create_config_path(root.path());
	DcsBridge::Internal::BridgeContextOwner owner(make_environment());
	auto& context = owner.get(config_path.c_str());
	start_flight(context, Core::StartMode::HotAir);
	TEST_EXPECT(tests, context.debug_csv_writer().is_ready());
	TEST_EXPECT(tests, !context.debug_indicator_exporter().visible());
	TEST_EXPECT(tests, context.debug_indicator_exporter().toggle().count == 0);
	TEST_EXPECT(tests, context.debug_indicator_exporter().visible());
	TEST_EXPECT(tests,
	            context.debug_indicator_exporter().export_latest(context.debug_csv_writer().status()).count == 0);
	release_flight(context);
	const auto path = root.path() / "log" / "debug.csv";
	const std::string csv = TestFiles::read_text_while_open(path);
	TEST_EXPECT(tests, csv.find("sequence,simulation_time_s,") == 0);
}

/// @brief 確認橋接端處理除錯顯示命令，拒絕無效 ID，並依有效命令切換可見性。
void test_debug_indicator_command_is_owned_by_bridge(Tests::Context& tests)
{
	TestFiles::TemporaryDirectory root("bdc");
	TEST_EXPECT(tests, root.valid());
	const std::string config_path = create_config_path(root.path());
	DcsBridge::Internal::BridgeContextOwner owner(make_environment());
	auto& context = owner.get(config_path.c_str());
	start_flight(context, Core::StartMode::HotAir);
	TEST_EXPECT(tests, !DcsBridge::Internal::handle_debug_indicator_command(context, -1, 1.0F));
	TEST_EXPECT(
	    tests,
	    DcsBridge::Internal::handle_debug_indicator_command(context, DcsIds::Commands::DebugIndicatorToggle, 0.0F));
	TEST_EXPECT(tests, !context.debug_indicator_exporter().visible());
	TEST_EXPECT(
	    tests,
	    DcsBridge::Internal::handle_debug_indicator_command(context, DcsIds::Commands::DebugIndicatorToggle, 1.0F));
	TEST_EXPECT(tests, context.debug_indicator_exporter().visible());
	TEST_EXPECT(
	    tests,
	    DcsBridge::Internal::handle_debug_indicator_command(context, DcsIds::Commands::DebugIndicatorToggle, 1.0F));
	TEST_EXPECT(tests, !context.debug_indicator_exporter().visible());
	release_flight(context);
}

/// @brief 確認釋放後開始新飛行會沿用 CSV 寫入器，且輸出從零時刻重新開始。
void test_release_then_start_reuses_context(Tests::Context& tests)
{
	TestFiles::TemporaryDirectory root("bcl");
	TEST_EXPECT(tests, root.valid());
	const std::string config_path = create_config_path(root.path());
	DcsBridge::Internal::BridgeContextOwner owner(make_environment());
	DcsBridge::Internal::BridgeContext& context = owner.get(config_path.c_str());
	auto* const writer = &context.state_csv_writer();

	// 驗證橋接端完成首次冷啟動
	start_flight(context, Core::StartMode::ColdGround);
	TEST_EXPECT(tests, context.output_store().read().has_value());

	// 確認釋放後沒有可讀輸出
	release_flight(context);
	TEST_EXPECT(tests, context.output_store().is_released());
	TEST_EXPECT(tests, !context.output_store().read().has_value());

	// 確認新飛行沿用寫入器且時間歸零
	start_flight(context, Core::StartMode::HotAir);
	TEST_EXPECT(tests, &context.state_csv_writer() == writer);
	TEST_EXPECT(tests, !context.output_store().is_released());
	const std::optional<Core::FrameOutput> output = context.output_store().read();
	TEST_EXPECT(tests, output.has_value());
	if (!output)
	{
		return;
	}
	TEST_EXPECT_NEAR(tests, output->simulation_time_s, 0.0, 0.0);
	const std::string log = TestFiles::read_text_while_open(root.path() / "log" / "fck1c_efm.log");
	TEST_EXPECT(tests, log.find(kRepeatedStartWarning) == std::string::npos);
}

/// @brief 確認飛行中重複啟動只記錄一次警告，並保留已發布的大氣輸入。
void test_repeated_start_warns_without_resetting_input(Tests::Context& tests)
{
	TestFiles::TemporaryDirectory root("bcw");
	TEST_EXPECT(tests, root.valid());
	const std::string config_path = create_config_path(root.path());
	DcsBridge::Internal::BridgeContextOwner owner(make_environment());
	DcsBridge::Internal::BridgeContext& context = owner.get(config_path.c_str());
	start_flight(context, Core::StartMode::HotGround);
	context.input_collector().publish_atmosphere(make_prepared_atmosphere(kPreparedAltitudeAslM));

	// 確認重複啟動保留已發布的大氣資料
	start_flight(context, Core::StartMode::HotAir);
	const Core::FrameInput retained = context.input_collector().snapshot(kPreparedStepS);
	TEST_EXPECT(tests, retained.availability.atmosphere);
	TEST_EXPECT_NEAR(tests, retained.atmosphere.altitude_asl_m, kPreparedAltitudeAslM, 0.0);
	const std::string log = TestFiles::read_text_while_open(root.path() / "log" / "fck1c_efm.log");

	// 核對重複啟動只記錄一次警告且未釋放飛行
	const std::size_t warning = log.find(kRepeatedStartWarning);
	TEST_EXPECT(tests, warning != std::string::npos);
	TEST_EXPECT(tests, log.find(kRepeatedStartWarning, warning + 1) == std::string::npos);
	TEST_EXPECT(tests, log.find("flight release") == std::string::npos);
}

/// @brief 確認橋接端逐筆取出待交付的質量變化，順序與發布順序相同。
void test_mass_delivery_drains_output_queue(Tests::Context& tests)
{
	TestFiles::TemporaryDirectory root("bcq");
	TEST_EXPECT(tests, root.valid());
	const std::string config_path = create_config_path(root.path());
	DcsBridge::Internal::BridgeContextOwner owner(make_environment());
	DcsBridge::Internal::BridgeContext& context = owner.get(config_path.c_str());
	start_flight(context, Core::StartMode::HotGround);
	Core::FrameOutput first;
	first.mass_effect = { true, { kFirstQueuedMassKg, {}, {} } };
	Core::FrameOutput second;
	second.mass_effect = { true, { kSecondQueuedMassKg, {}, {} } };
	context.output_store().publish(first);
	context.output_store().publish(second);
	const Core::MassDeltaResult first_result = context.take_flight_mass_delta();
	const Core::MassDeltaResult second_result = context.take_flight_mass_delta();
	TEST_EXPECT(tests, first_result.available);
	TEST_EXPECT(tests, second_result.available);
	TEST_EXPECT_NEAR(tests, first_result.delta.mass_kg, kFirstQueuedMassKg, 0.0);
	TEST_EXPECT_NEAR(tests, second_result.delta.mass_kg, kSecondQueuedMassKg, 0.0);
	TEST_EXPECT(tests, !context.take_flight_mass_delta().available);
}

/// @brief 確認多個首次回呼取得同一橋接內容，且只初始化一次座艙 API。
void test_concurrent_first_callbacks_share_context(Tests::Context& tests)
{
	TestFiles::TemporaryDirectory root("bcc");
	TEST_EXPECT(tests, root.valid());
	const std::string config_path = create_config_path(root.path());
	g_cockpit_api_requests.store(0);
	DcsBridge::Internal::BridgeContextOwner owner(make_environment());
	TEST_EXPECT(tests, owner.try_get() == nullptr);

	// 並行觸發尚未初始化的橋接回呼
	std::array<DcsBridge::Internal::BridgeContext*, kConcurrentCallbackCount> contexts = {};
	std::vector<std::thread> callbacks;
	for (std::size_t index = 0; index < contexts.size(); ++index)
	{
		callbacks.emplace_back(
		    [&owner, &config_path, &contexts, index]()
		    {
			    contexts[index] = &owner.get(config_path.c_str());
		    });
	}
	for (std::thread& callback : callbacks)
	{
		callback.join();
	}

	// 核對回呼取得同一橋接內容及單次初始化
	for (const auto* context : contexts)
	{
		TEST_EXPECT(tests, context == contexts[0]);
	}
	TEST_EXPECT(tests, owner.try_get() == contexts[0]);
	TEST_EXPECT(tests, g_cockpit_api_requests.load() == 1);
}

struct CoreActionCounters
{
	std::atomic<int> active = 0;
	std::atomic<int> peak = 0;
	std::atomic<int> completed = 0;
};

/// @brief 執行指定的核心測試操作並更新同時執行計數。
void perform_test_core_action(DcsBridge::Internal::BridgeContext& context, CoreActionCounters& counters, int action)
{
	(void)context.perform_core_action({ "test_execution_mutex_serializes_core_actions" },
	                                  [&counters, action](Core::Fck1cEfm& core)
	                                  {
		                                  const int active = ++counters.active;
		                                  counters.peak.store((std::max)(counters.peak.load(), active));
		                                  core.set_easy_flight((action % 2) == 0);
		                                  ++counters.completed;
		                                  --counters.active;
	                                  });
}

/// @brief 為同一組橋接內容與計數器依序執行核心操作。
void perform_test_core_actions(DcsBridge::Internal::BridgeContext& context, CoreActionCounters& counters)
{
	for (int action = 0; action < kCoreActionsPerCallback; ++action)
	{
		perform_test_core_action(context, counters, action);
	}
}

/// @brief 在多個回呼執行緒共用橋接內容時，確認核心操作的同時執行數不超過一。
void test_execution_mutex_serializes_core_actions(Tests::Context& tests)
{
	TestFiles::TemporaryDirectory root("bcm");
	TEST_EXPECT(tests, root.valid());
	const std::string config_path = create_config_path(root.path());
	DcsBridge::Internal::BridgeContextOwner owner(make_environment());
	DcsBridge::Internal::BridgeContext& context = owner.get(config_path.c_str());
	start_flight(context, Core::StartMode::HotGround);
	CoreActionCounters counters;
	std::vector<std::thread> callbacks;
	for (std::size_t index = 0; index < kConcurrentCallbackCount; ++index)
	{
		callbacks.emplace_back(
		    [&context, &counters]()
		    {
			    perform_test_core_actions(context, counters);
		    });
	}
	for (std::thread& callback : callbacks)
	{
		callback.join();
	}
	TEST_EXPECT(tests, counters.peak.load() == 1);
	TEST_EXPECT(tests,
	            counters.completed.load() == static_cast<int>(kConcurrentCallbackCount) * kCoreActionsPerCallback);
}

/// @brief 確認持有核心執行鎖時，回呼仍可發布大氣輸入。
void test_input_collection_does_not_wait_for_core(Tests::Context& tests)
{
	TestFiles::TemporaryDirectory root("bcu");
	TEST_EXPECT(tests, root.valid());
	const std::string config_path = create_config_path(root.path());
	DcsBridge::Internal::BridgeContextOwner owner(make_environment());
	DcsBridge::Internal::BridgeContext& context = owner.get(config_path.c_str());

	// 持有核心鎖時從另一執行緒發布輸入
	std::unique_lock<std::mutex> core_lock(context.execution_mutex());
	auto input_update =
	    std::async(std::launch::async,
	               [&context]()
	               {
		               context.input_collector().publish_atmosphere(make_prepared_atmosphere(kPreparedAltitudeAslM));
	               });

	// 確認發布可在核心鎖仍持有時完成
	const bool completed_while_core_locked =
	    input_update.wait_for(kInputConcurrencyTimeout) == std::future_status::ready;
	core_lock.unlock();
	input_update.get();
	TEST_EXPECT(tests, completed_while_core_locked);
	TEST_EXPECT(tests, context.input_collector().snapshot(kPreparedStepS).availability.atmosphere);
}

/// @brief 確認橋接內容已釋放後不執行核心操作，並記錄拒絕原因。
void test_core_action_rejects_released_flight(Tests::Context& tests)
{
	TestFiles::TemporaryDirectory root("bcr");
	TEST_EXPECT(tests, root.valid());
	const std::string config_path = create_config_path(root.path());
	DcsBridge::Internal::BridgeContextOwner owner(make_environment());
	DcsBridge::Internal::BridgeContext& context = owner.get(config_path.c_str());
	start_flight(context, Core::StartMode::HotGround);
	release_flight(context);
	bool action_executed = false;
	const bool completed = context.perform_core_action({ "test_released_action" },
	                                                   [&action_executed](Core::Fck1cEfm&)
	                                                   {
		                                                   action_executed = true;
	                                                   });
	TEST_EXPECT(tests, !completed);
	TEST_EXPECT(tests, !action_executed);
	const std::string log = TestFiles::read_text_while_open(root.path() / "log" / "fck1c_efm.log");
	TEST_EXPECT(tests, log.find("callback=test_released_action invalid lifecycle state=released") != std::string::npos);
}

/// @brief 確認釋放飛行會清除已收集的大氣輸入可用旗標。
void test_release_clears_previous_frame_input(Tests::Context& tests)
{
	TestFiles::TemporaryDirectory root("bcp");
	TEST_EXPECT(tests, root.valid());
	const std::string config_path = create_config_path(root.path());
	DcsBridge::Internal::BridgeContextOwner owner(make_environment());
	DcsBridge::Internal::BridgeContext& context = owner.get(config_path.c_str());
	start_flight(context, Core::StartMode::HotGround);
	context.input_collector().publish_atmosphere(make_prepared_atmosphere(kPreviousFlightAltitudeAslM));
	release_flight(context);
	TEST_EXPECT(tests, !context.input_collector().snapshot(kPreparedStepS).availability.atmosphere);
}

/// @brief 確認無效組態的診斷會寫入橋接的事件紀錄。
void test_configuration_loader_reports_to_event_log(Tests::Context& tests)
{
	TestFiles::TemporaryDirectory root("bcl");
	TEST_EXPECT(tests, root.valid());
	const std::string config_path = create_config_path(root.path());
	DcsBridge::Internal::BridgeContextOwner owner(make_environment());
	(void)owner.get(config_path.c_str());
	const auto configuration_path = root.path() / "FM" / "LoaderBridgeTests.jsonc";
	TestFiles::write_text(configuration_path, "{\"value\": 2}\n");
	const auto loaded = Configuration::load<BridgeTestConfiguration>("LoaderBridgeTests.jsonc");
	TEST_EXPECT(tests, loaded.succeeded());
	if (loaded.succeeded())
		TEST_EXPECT(tests, loaded.value().value == 2.0);

	TestFiles::write_text(configuration_path, "{\"extra\": 1}\n");
	const auto rejected = Configuration::load<BridgeTestConfiguration>("LoaderBridgeTests.jsonc");
	TEST_EXPECT(tests, !rejected.succeeded());
	if (!rejected.succeeded())
	{
		TEST_EXPECT(tests, rejected.error().file.filename() == "LoaderBridgeTests.jsonc");
		TEST_EXPECT(tests, rejected.error().field == "/extra");
		const auto log = TestFiles::read_text_while_open(root.path() / "log" / "fck1c_efm.log");
		TEST_EXPECT(tests, log.find(rejected.error().message()) != std::string::npos);
	}
}

/// @brief 確認單獨載入失敗保留飛行輸出，重啟失敗則釋放輸出並記錄診斷。
void test_configuration_error_survives_failed_restart(Tests::Context& tests)
{
	TestFiles::TemporaryDirectory root("bcf");
	TEST_EXPECT(tests, root.valid());
	const std::string config_path = create_config_path(root.path());
	DcsBridge::Internal::BridgeContextOwner owner(make_environment());
	auto& context = owner.get(config_path.c_str());
	start_flight(context, Core::StartMode::HotGround);
	TEST_EXPECT(tests, context.output_store().read().has_value());
	auto loaded = Configuration::load<Core::Systems::Dflcc::ControlLawConfiguration>("DFLCC/ControlLaws.jsonc");
	TEST_EXPECT(tests, loaded.succeeded());
	if (loaded.succeeded())
		TEST_EXPECT(tests, loaded.value().direct_mapping.pitch.gain == 1.0);

	// 以多餘欄位觸發載入錯誤並核對診斷
	TestFiles::write_text(root.path() / "FM" / "DFLCC" / "ControlLaws.jsonc", "{\"extra\": 1}\n");
	auto rejected = Configuration::load<Core::Systems::Dflcc::ControlLawConfiguration>("DFLCC/ControlLaws.jsonc");
	TEST_EXPECT(tests, !rejected.succeeded());
	if (!rejected.succeeded())
	{
		TEST_EXPECT(tests, rejected.error().file.filename() == "ControlLaws.jsonc");
		TEST_EXPECT(tests, rejected.error().field == "/extra");
		TEST_EXPECT(tests, rejected.error().reason == "多餘的欄位");
	}

	// 確認單獨載入失敗仍保留飛行輸出
	TEST_EXPECT(tests, context.output_store().read().has_value());

	// 確認重啟失敗會釋放飛行
	bool failed = false;
	try
	{
		start_flight(context, Core::StartMode::HotAir);
	}
	catch (const std::exception&)
	{
		failed = true;
	}
	TEST_EXPECT(tests, failed);
	TEST_EXPECT(tests, !context.output_store().read().has_value());
	TEST_EXPECT(tests, context.output_store().is_released());

	// 檢查事件紀錄的錯誤欄位與原因
	const std::string log = TestFiles::read_text_while_open(root.path() / "log" / "fck1c_efm.log");
	TEST_EXPECT(tests, log.find("欄位=/extra") != std::string::npos);
	TEST_EXPECT(tests, log.find("多餘的欄位") != std::string::npos);
	TEST_EXPECT(tests, log.find("[Error]") != std::string::npos);
}

}

void run_bridge_context_tests(Tests::Context& context)
{
	test_module_paths_preserve_long_config_paths(context);
	test_first_callback_initializes_once(context);
	test_files_ready_before_flight(context);
	test_debug_tools_share_core_channels(context);
	test_debug_indicator_command_is_owned_by_bridge(context);
	test_release_then_start_reuses_context(context);
	test_repeated_start_warns_without_resetting_input(context);
	test_mass_delivery_drains_output_queue(context);
	test_concurrent_first_callbacks_share_context(context);
	test_execution_mutex_serializes_core_actions(context);
	test_input_collection_does_not_wait_for_core(context);
	test_core_action_rejects_released_flight(context);
	test_release_clears_previous_frame_input(context);
	test_configuration_loader_reports_to_event_log(context);
	test_configuration_error_survives_failed_restart(context);
}
