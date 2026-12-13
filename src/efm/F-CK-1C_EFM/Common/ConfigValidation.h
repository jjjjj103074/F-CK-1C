#pragma once

#include <cmath>
#include <initializer_list>
#include <iterator>

namespace Common
{
/// @brief 初始化清單中的數值皆為有限值時回傳 true。
inline bool all_finite(std::initializer_list<double> values)
{
	for (const double value : values)
	{
		if (!std::isfinite(value))
		{
			return false;
		}
	}
	return true;
}

/// @brief 可迭代範圍中的數值皆為有限值時回傳 true。
template <typename Range> bool all_finite(const Range& values)
{
	for (const double value : values)
	{
		if (!std::isfinite(value))
		{
			return false;
		}
	}
	return true;
}

/// @brief 輸入範圍非空且數值有限、嚴格遞增時回傳 true。
template <typename Range> bool finite_strictly_increasing(const Range& values)
{
	// 驗證範圍具有有限的首值
	if (values.begin() == values.end())
	{
		return false;
	}
	auto previous = values.begin();
	if (!std::isfinite(*previous))
	{
		return false;
	}

	// 驗證其餘數值嚴格遞增且有限
	for (auto current = std::next(previous); current != values.end(); ++current)
	{
		if (!std::isfinite(*current) || *current <= *previous)
		{
			return false;
		}
		previous = current;
	}
	return true;
}
}
