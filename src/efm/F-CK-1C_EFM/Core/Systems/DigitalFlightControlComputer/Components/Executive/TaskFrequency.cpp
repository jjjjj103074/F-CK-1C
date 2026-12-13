#include "TaskFrequency.h"

#include <limits>
#include <numeric>
#include <stdexcept>

namespace Core::Systems::Dflcc
{
namespace
{
constexpr std::uint64_t kNanosecondsPerSecond = 1'000'000'000;
}

TaskFrequency::TaskFrequency(std::uint32_t numerator, std::uint32_t denominator)
    : numerator_(numerator),
      denominator_(denominator)
{
	// 驗證頻率大於零且符合奈秒解析度
	if (numerator == 0 || denominator == 0 || numerator > kNanosecondsPerSecond * denominator)
	{
		throw std::invalid_argument("DFLCC task frequency must be positive and at most 1 GHz.");
	}

	// 約分頻率，使分子與分母互質
	const auto divisor = std::gcd(numerator, denominator);
	numerator_ /= divisor;
	denominator_ /= divisor;
}

std::uint32_t TaskFrequency::numerator() const noexcept
{
	return numerator_;
}

std::uint32_t TaskFrequency::denominator() const noexcept
{
	return denominator_;
}

double TaskFrequency::period_s() const noexcept
{
	return static_cast<double>(denominator_) / numerator_;
}

std::chrono::nanoseconds TaskFrequency::tick_time(std::uint64_t tick) const
{
	// 將單一週期拆為整數奈秒與餘數
	const std::uint64_t period_numerator = kNanosecondsPerSecond * denominator_;
	const std::uint64_t whole_period = period_numerator / numerator_;
	const std::uint64_t remainder = period_numerator % numerator_;

	// 檢查整數部分的總奈秒數能否表示
	const auto maximum = static_cast<std::uint64_t>((std::numeric_limits<std::chrono::nanoseconds::rep>::max)());
	if (tick > maximum / whole_period)
	{
		throw std::overflow_error("DFLCC task schedule exceeded its time range.");
	}

	// 分別計算整數與小數部分，避免直接以週期分子相乘溢位
	// 小數部分的最後一項先乘兩個小於 32 位元分子的餘數，乘積可由 uint64_t 表示
	const std::uint64_t whole = tick * whole_period;
	const std::uint64_t fraction = (tick / numerator_) * remainder + ((tick % numerator_) * remainder) / numerator_;

	// 確認加上小數部分後仍在奈秒型別範圍內
	if (fraction > maximum - whole)
	{
		throw std::overflow_error("DFLCC task schedule exceeded its time range.");
	}
	return std::chrono::nanoseconds(static_cast<std::chrono::nanoseconds::rep>(whole + fraction));
}
}
