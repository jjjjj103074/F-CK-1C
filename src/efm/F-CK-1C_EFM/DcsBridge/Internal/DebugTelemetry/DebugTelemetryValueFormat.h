#pragma once

#include "../../../Core/Contracts/Diagnostics/DebugTelemetryTypes.h"

#include <charconv>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>

namespace DcsBridge
{
namespace Internal
{
namespace Detail
{
inline constexpr std::size_t kNumericBufferCapacity = 64;
inline constexpr int kRoundTripDoubleDigits = std::numeric_limits<double>::max_digits10;

/// @brief 以可往返轉換的精度格式化浮點數，無法轉換時拋出例外。
inline std::string format_number(double value)
{
	char buffer[kNumericBufferCapacity];
	const std::to_chars_result result =
	    std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::general, kRoundTripDoubleDigits);
	if (result.ec != std::errc())
	{
		throw std::runtime_error("Debug telemetry could not format a double.");
	}
	return std::string(buffer, result.ptr);
}

/// @brief 回傳帶符號整數的十進位文字，無法轉換時拋出例外。
inline std::string format_number(std::int64_t value)
{
	char buffer[kNumericBufferCapacity];
	const std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer), value);
	if (result.ec != std::errc())
	{
		throw std::runtime_error("Debug telemetry could not format an integer.");
	}
	return std::string(buffer, result.ptr);
}

/// @brief 依遙測值類型選用輸出格式。
struct DebugTelemetryValueVisitor
{
	/// @brief 回傳保留精度的浮點文字。
	std::string operator()(double value) const
	{
		return format_number(value);
	}
	/// @brief 回傳整數的十進位文字。
	std::string operator()(std::int64_t value) const
	{
		return format_number(value);
	}
	/// @brief 將布林值表示為 True 或 False。
	std::string operator()(bool value) const
	{
		return value ? "True" : "False";
	}
	/// @brief 回傳原始文字值，欄位轉義由輸出端處理。
	std::string operator()(const std::string& value) const
	{
		return value;
	}
};
}

/// @brief 轉換遙測值為 CSV 欄位轉義前的文字，數值轉換失敗時拋出例外。
inline std::string format_debug_telemetry_value(const Core::DebugTelemetryValue& value)
{
	return std::visit(Detail::DebugTelemetryValueVisitor{}, value);
}
}
}
