#pragma once

namespace Common
{
// 正規化按鈕按下門檻
inline constexpr double kCommandPressThreshold = 0.5;

/// @brief 正規化按鈕指令值大於按下門檻時回傳 true。
constexpr bool command_value_is_pressed(double value_normalized, double threshold = kCommandPressThreshold) noexcept
{
	return value_normalized > threshold;
}
}
