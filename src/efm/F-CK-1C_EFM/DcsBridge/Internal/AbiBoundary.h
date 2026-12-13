#pragma once

#include <exception>

namespace DcsBridge
{
namespace Internal
{
class EventLog;

/// @brief 回報 DLL 匯出回呼擷取的例外。取得事件日誌時先嘗試寫入，否則輸出至除錯器。
void report_abi_exception(const char* callback, const std::exception_ptr& exception, EventLog* event_log) noexcept;
}
}

#define FCK1C_ABI_CATCH_VOID(callback, event_log, cleanup)                                                             \
	catch (...)                                                                                                        \
	{                                                                                                                  \
		(void)(cleanup);                                                                                               \
		::DcsBridge::Internal::report_abi_exception(callback, std::current_exception(), event_log);                    \
	}

#define FCK1C_ABI_CATCH_RETURN(callback, event_log, neutral, cleanup)                                                  \
	catch (...)                                                                                                        \
	{                                                                                                                  \
		(void)(cleanup);                                                                                               \
		::DcsBridge::Internal::report_abi_exception(callback, std::current_exception(), event_log);                    \
		return neutral;                                                                                                \
	}
