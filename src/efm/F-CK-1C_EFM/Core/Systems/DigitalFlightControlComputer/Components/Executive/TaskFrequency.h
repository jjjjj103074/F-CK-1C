#pragma once

#include <chrono>
#include <cstdint>

namespace Core::Systems::Dflcc
{
/// @brief 以兩個正整數表示任務的精確頻率（Hz）。
class TaskFrequency final
{
public:
	/// @brief 驗證並約分任務頻率。
	/// @param numerator 頻率分子。
	/// @param denominator 頻率分母，預設為 1。
	/// @throws std::invalid_argument 任一參數為零，或頻率超過奈秒解析度的 1 GHz。
	explicit TaskFrequency(std::uint32_t numerator, std::uint32_t denominator = 1);

	/// @brief 取得約分後的頻率分子。
	std::uint32_t numerator() const noexcept;

	/// @brief 取得約分後的頻率分母。
	std::uint32_t denominator() const noexcept;

	/// @brief 回傳傳入任務入口的固定週期（秒）。
	double period_s() const noexcept;

	/// @brief 依從零時刻起的完整週期數計算絕對到期時間。
	/// @param tick 週期序號，首個任務使用 1。
	/// @return 向下取整至奈秒的預定模擬時間。
	/// @throws std::overflow_error 到期時間超出 std::chrono::nanoseconds 的範圍。
	std::chrono::nanoseconds tick_time(std::uint64_t tick) const;

private:
	std::uint32_t numerator_;
	std::uint32_t denominator_;
};
}
