#pragma once

namespace Common
{
struct LinearTable
{
	const double* x = nullptr;
	const double* values = nullptr;
	unsigned size = 0;
};

/// @brief 回傳輸入在索引前一節點與該節點之間的線性插值。
inline double interpolate_segment(const LinearTable& table, unsigned index, double input)
{
	const double denominator = table.x[index] - table.x[index - 1];
	return ((table.values[index] - table.values[index - 1]) / denominator * input) +
	       (table.x[index] * table.values[index - 1] - table.x[index - 1] * table.values[index]) / denominator;
}

/// @brief 依輸入查表並線性插值，超出範圍時回傳端點值。
/// @param table 非空且橫座標嚴格遞增的查表資料。
inline double lerp(const LinearTable& table, double input)
{
	// 查找包含輸入的區間
	for (unsigned index = 0; index < table.size; ++index)
	{
		if (!(input <= table.x[index]))
		{
			continue;
		}

		// 在下端點或有效區間回傳查表值
		if (index == 0)
		{
			return table.values[0];
		}
		return interpolate_segment(table, index, input);
	}
	return table.values[table.size - 1];
}
}
