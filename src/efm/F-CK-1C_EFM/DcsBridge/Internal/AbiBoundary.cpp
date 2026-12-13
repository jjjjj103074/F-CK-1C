#include "AbiBoundary.h"

#include "EventLog.h"
#include "../../Core/Diagnostics/ExecutionError.h"

#include <cstdio>
#include <exception>
#include <windows.h>

namespace
{
constexpr size_t kAbiErrorMessageCapacity = 1400;
constexpr const char* kUnknownException = "unknown C++ exception";

struct AbiErrorOutput
{
	char* data;
	size_t capacity;
	const char* callback;
};

/// @brief 將核心錯誤的責任單位類型轉成日誌識別字。
const char* owner_type_name(Core::ExecutionOwnerType owner_type)
{
	switch (owner_type)
	{
	case Core::ExecutionOwnerType::System:
		return "system";
	case Core::ExecutionOwnerType::SimulationModel:
		return "simulation_model";
	}
	return "unknown";
}

/// @brief 將回呼名稱與例外原因寫入診斷緩衝區。
void format_standard_exception(const AbiErrorOutput& output, const char* reason) noexcept
{
	std::snprintf(output.data,
	              output.capacity,
	              "callback=%s unhandled_exception=%s caught_at=c_abi_boundary",
	              output.callback,
	              reason);
}

/// @brief 將核心錯誤的責任單位、操作與原因寫入診斷緩衝區。
void format_execution_error(const AbiErrorOutput& output, const Core::ExecutionError& error) noexcept
{
	const Core::ExecutionErrorDetails& details = error.details();
	std::snprintf(output.data,
	              output.capacity,
	              "callback=%s source=%s owner=%s operation=%s reason=%s "
	              "caught_at=c_abi_boundary",
	              output.callback,
	              owner_type_name(details.owner_type),
	              details.owner.c_str(),
	              details.operation.c_str(),
	              details.reason.c_str());
}

/// @brief 依例外種類將錯誤資訊寫入診斷緩衝區。
void format_exception(const AbiErrorOutput& output, const std::exception_ptr& exception) noexcept
{
	if (!exception)
	{
		format_standard_exception(output, kUnknownException);
		return;
	}
	try
	{
		std::rethrow_exception(exception);
	}
	catch (const Core::ExecutionError& error)
	{
		format_execution_error(output, error);
	}
	catch (const std::exception& error)
	{
		format_standard_exception(output, error.what());
	}
	catch (...)
	{
		format_standard_exception(output, kUnknownException);
	}
}

/// @brief 將 EFM 錯誤訊息寫到 Windows 除錯輸出。
void write_debug_output(const char* message) noexcept
{
	OutputDebugStringA("[F-CK-1C EFM] ");
	OutputDebugStringA(message);
	OutputDebugStringA("\n");
}
}

namespace DcsBridge
{
namespace Internal
{
void report_abi_exception(const char* callback, const std::exception_ptr& exception, EventLog* event_log) noexcept
{
	char message[kAbiErrorMessageCapacity];
	format_exception({ message, sizeof(message), callback }, exception);

	// 嘗試寫入事件日誌
	if (event_log != nullptr)
	{
		try
		{
			if (event_log->write({ EventLevel::Error, std::nullopt, message }))
			{
				return;
			}
		}
		catch (...)
		{
		}
	}

	// 日誌無法使用時回報到除錯輸出
	write_debug_output(message);
}
}
}
