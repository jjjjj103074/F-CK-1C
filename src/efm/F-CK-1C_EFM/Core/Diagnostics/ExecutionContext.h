#pragma once

#include "ExecutionError.h"

#include <exception>
#include <string>
#include <string_view>
#include <utility>

namespace Core
{
namespace Diagnostics
{
inline constexpr const char* kUnknownExceptionReason = "unknown C++ exception";

struct ExecutionScope
{
	ExecutionOwnerType owner_type;
	std::string_view owner;
	std::string_view operation;
};

/// @brief 執行指定動作並轉交原回傳值，為一般例外補上執行者及操作名稱。
/// @param scope 執行者型別、名稱及操作名稱。
/// @param action 要執行的無參數操作。
template <typename Action> decltype(auto) invoke_with_execution_context(const ExecutionScope& scope, Action&& action)
{
	// 執行原操作
	try
	{
		return std::forward<Action>(action)();
	}
	// 保留已有執行脈絡的例外
	catch (const ExecutionError&)
	{
		throw;
	}
	// 以原始原因或未知例外原因建立執行診斷
	catch (const std::exception& error)
	{
		throw ExecutionError(
		    { scope.owner_type, std::string(scope.owner), std::string(scope.operation), error.what() });
	}
	catch (...)
	{
		throw ExecutionError(
		    { scope.owner_type, std::string(scope.owner), std::string(scope.operation), kUnknownExceptionReason });
	}
}
}
}
