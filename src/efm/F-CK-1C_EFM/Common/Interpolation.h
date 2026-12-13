#pragma once

#include <cmath>
#include <stdexcept>

namespace Common
{
/// @brief 依輸入正負選擇對應端點的絕對值作比例，回傳縮放後的值。
/// @throws std::domain_error 輸入或任一端點為非有限值。
inline double rescale(double input, double min, double max)
{
	// 驗證輸入與縮放端點均為有限值
	if (!std::isfinite(input))
	{
		throw std::domain_error("Common::rescale input is not finite.");
	}
	if (!std::isfinite(min))
	{
		throw std::domain_error("Common::rescale minimum is not finite.");
	}
	if (!std::isfinite(max))
	{
		throw std::domain_error("Common::rescale maximum is not finite.");
	}

	// 依輸入正負選擇縮放比例
	return input >= 0.0 ? input * std::fabs(max) : input * std::fabs(min);
}

/// @brief 依比例 t 回傳從目前值至目標值的線性插值或外插值。
inline double smooth_lerp(double current, double target, double t)
{
	return current + (target - current) * t;
}
}
