#include "TestHarness.h"
#include "TestFileUtils.h"

#include "DcsBridge/Internal/AbiBoundary.h"
#include "DcsBridge/Internal/EventLog.h"
#include "DcsBridge/Internal/LegacyDebugInfoAdapter.h"
#include "DcsBridge/Internal/ProcessBridgeContext.h"
#include "Core/Diagnostics/ExecutionError.h"

#include <exception>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace
{
constexpr int kUnknownThrownValue = 42;
constexpr double kNeutralResult = -1.0;

/// @brief 注入建立核心時的組態錯誤，供初始化失敗測試使用。
std::unique_ptr<Core::Fck1cEfm> throw_during_core_creation(Core::DebugTelemetrySink&)
{
	throw std::runtime_error("configuration failure");
}

/// @brief 提供未繫結函式的座艙 API 測試值。
cockpit_param_api provide_empty_cockpit_api()
{
	return {};
}

/// @brief 讀取暫存模組下仍可能開啟的事件紀錄。
std::string read_log(const TestFiles::TemporaryDirectory& root)
{
	return TestFiles::read_text_while_open(root.path() / "log" / "fck1c_efm.log");
}

/// @brief 將標準例外交由 ABI 紀錄器處理。
void report_standard_exception(DcsBridge::Internal::EventLog& log)
{
	try
	{
		throw std::runtime_error("test failure");
	}
	catch (...)
	{
		DcsBridge::Internal::report_abi_exception("test_callback", std::current_exception(), &log);
	}
}

/// @brief 將非標準例外交由 ABI 紀錄器處理。
void report_unknown_exception(DcsBridge::Internal::EventLog& log)
{
	try
	{
		throw kUnknownThrownValue;
	}
	catch (...)
	{
		DcsBridge::Internal::report_abi_exception("unknown_callback", std::current_exception(), &log);
	}
}

/// @brief 將帶回呼名稱的執行錯誤交由 ABI 紀錄器處理。
void report_execution_error(DcsBridge::Internal::EventLog& log,
                            const char* callback,
                            const Core::ExecutionErrorDetails& details)
{
	try
	{
		throw Core::ExecutionError(details);
	}
	catch (...)
	{
		DcsBridge::Internal::report_abi_exception(callback, std::current_exception(), &log);
	}
}

/// @brief 觸發有回傳值的 ABI 錯誤路徑，並記錄是否執行清理。
double guarded_return(DcsBridge::Internal::EventLog& log, bool& cleanup_called)
try
{
	throw std::runtime_error("guarded failure");
}
FCK1C_ABI_CATCH_RETURN("guarded_return", &log, kNeutralResult, cleanup_called = true)

/// @brief 觸發無回傳值的 ABI 錯誤路徑，並記錄是否執行清理。
void guarded_void(DcsBridge::Internal::EventLog& log, bool& cleanup_called)
try
{
	throw std::runtime_error("guarded void failure");
}
FCK1C_ABI_CATCH_VOID("guarded_void", &log, cleanup_called = true)

/// @brief 檢查標準、未知及結構化執行錯誤的事件紀錄內容。
void test_exception_details_are_logged(Tests::Context& context)
{
	TestFiles::TemporaryDirectory root;
	DcsBridge::Internal::EventLog log(root.path().string().c_str());
	// 觸發標準與未知 C++ 例外
	report_standard_exception(log);
	report_unknown_exception(log);

	// 觸發含作業歸屬與原因的核心錯誤
	report_execution_error(
	    log,
	    "ed_fm_simulate",
	    { Core::ExecutionOwnerType::SimulationModel, "aerodynamics", "step", "Common::rescale input is not finite." });
	report_execution_error(log,
	                       "ed_fm_hot_start",
	                       { Core::ExecutionOwnerType::System, "fuel", "create", "factory failed" });
	report_execution_error(log,
	                       "ed_fm_hot_start",
	                       { Core::ExecutionOwnerType::System, "engine", "setup", "declaration failed" });
	report_execution_error(log,
	                       "ed_fm_set_command",
	                       { Core::ExecutionOwnerType::System, "landing_gear", "handle_command", "handler failed" });
	report_execution_error(
	    log,
	    "ed_fm_hot_start",
	    { Core::ExecutionOwnerType::SimulationModel, "propulsion", "create", "configuration failed" });

	// 核對基本例外與核心作業錯誤的紀錄欄位
	const std::string content = read_log(root);
	TEST_EXPECT(context,
	            content.find("][-][ERROR] callback=test_callback unhandled_exception=test failure "
	                         "caught_at=c_abi_boundary\n") != std::string::npos);
	TEST_EXPECT(context,
	            content.find("][-][ERROR] callback=unknown_callback "
	                         "unhandled_exception=unknown C++ exception "
	                         "caught_at=c_abi_boundary\n") != std::string::npos);
	TEST_EXPECT(context,
	            content.find("][-][ERROR] callback=ed_fm_simulate source=simulation_model "
	                         "owner=aerodynamics operation=step "
	                         "reason=Common::rescale input is not finite. "
	                         "caught_at=c_abi_boundary\n") != std::string::npos);
	TEST_EXPECT(context,
	            content.find("callback=ed_fm_hot_start source=system owner=fuel "
	                         "operation=create reason=factory failed") != std::string::npos);
	TEST_EXPECT(context,
	            content.find("callback=ed_fm_hot_start source=system owner=engine "
	                         "operation=setup reason=declaration failed") != std::string::npos);
	TEST_EXPECT(context,
	            content.find("callback=ed_fm_set_command source=system "
	                         "owner=landing_gear operation=handle_command "
	                         "reason=handler failed") != std::string::npos);
	TEST_EXPECT(context,
	            content.find("callback=ed_fm_hot_start source=simulation_model "
	                         "owner=propulsion operation=create "
	                         "reason=configuration failed") != std::string::npos);
}

/// @brief 檢查兩種 ABI 防護都執行清理，有回傳值的路徑回傳中性值。
void test_guard_returns_neutral_and_runs_cleanup(Tests::Context& context)
{
	TestFiles::TemporaryDirectory root;
	DcsBridge::Internal::EventLog log(root.path().string().c_str());
	bool return_cleanup_called = false;
	bool void_cleanup_called = false;

	// 核對清理及安全回傳值
	TEST_EXPECT_NEAR(context, guarded_return(log, return_cleanup_called), kNeutralResult, 0.0);
	guarded_void(log, void_cleanup_called);
	TEST_EXPECT(context, return_cleanup_called);
	TEST_EXPECT(context, void_cleanup_called);

	// 檢查兩種回呼錯誤已寫入紀錄
	const std::string content = read_log(root);
	TEST_EXPECT(context,
	            content.find("callback=guarded_return unhandled_exception=guarded failure") != std::string::npos);
	TEST_EXPECT(context,
	            content.find("callback=guarded_void unhandled_exception=guarded void failure") != std::string::npos);
}

/// @brief 檢查未配置事件紀錄器時，ABI 錯誤回報仍能返回。
void test_missing_log_does_not_throw(Tests::Context& context)
{
	bool returned = false;
	try
	{
		throw std::runtime_error("initialization failure");
	}
	catch (...)
	{
		DcsBridge::Internal::report_abi_exception("initialization_callback", std::current_exception(), nullptr);
		returned = true;
	}
	TEST_EXPECT(context, returned);
}

/// @brief 檢查程序內容保留初始化例外，並在取用失敗內容時揭露錯誤。
void test_process_context_exposes_initialization_failure(Tests::Context& context)
{
	DcsBridge::Internal::ProcessBridgeContext process_context(provide_empty_cockpit_api,
	                                                          throw_during_core_creation,
	                                                          nullptr);
	TEST_EXPECT(context, process_context.try_event_log() == nullptr);

	// 確認取得內容時會回報原始初始化錯誤
	bool initialization_error_caught = false;
	try
	{
		(void)process_context.get(nullptr);
	}
	catch (const std::runtime_error& error)
	{
		initialization_error_caught = std::string(error.what()) == "configuration failure";
	}
	TEST_EXPECT(context, initialization_error_caught);
}

/// @brief 檢查停用的除錯回呼回傳中性值，且只清除可寫入的緩衝區。
void test_legacy_debug_info_returns_neutral_values(Tests::Context& context)
{
	char buffer[] = "stale";
	TEST_EXPECT(context, !DcsBridge::Internal::legacy_debug_info_enabled());
	TEST_EXPECT(context, DcsBridge::Internal::clear_legacy_debug_watch_buffer(buffer, sizeof(buffer)) == 0);
	TEST_EXPECT(context, buffer[0] == '\0');

	// 確認空指標或零長度時不寫入
	TEST_EXPECT(context, DcsBridge::Internal::clear_legacy_debug_watch_buffer(nullptr, 8) == 0);
	buffer[0] = 'x';
	TEST_EXPECT(context, DcsBridge::Internal::clear_legacy_debug_watch_buffer(buffer, 0) == 0);
	TEST_EXPECT(context, buffer[0] == 'x');
}
}

void run_abi_boundary_tests(Tests::Context& context)
{
	test_exception_details_are_logged(context);
	test_guard_returns_neutral_and_runs_cleanup(context);
	test_missing_log_does_not_throw(context);
	test_process_context_exposes_initialization_failure(context);
	test_legacy_debug_info_returns_neutral_values(context);
}
