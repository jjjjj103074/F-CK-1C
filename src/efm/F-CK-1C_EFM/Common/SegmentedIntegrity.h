#pragma once

#include <array>
#include <cstddef>

namespace Common
{
template <std::size_t SegmentCount> class SegmentedIntegrity final
{
public:
	/// @brief 建立所有分段均完好的完整度狀態。
	SegmentedIntegrity()
	{
		reset();
	}

	/// @brief 將各分段及整體完整度還原為 1。
	void reset()
	{
		segments_.fill(1.0);
		integrity_ = 1.0;
	}

	/// @brief 更新指定分段的完整度並重新計算整體值，越界索引保持原值。
	void apply(std::size_t segment, double integrity)
	{
		// 驗證分段索引
		if (segment >= SegmentCount)
		{
			return;
		}

		// 儲存分段完整度並更新乘積
		segments_[segment] = integrity;
		refresh();
	}

	/// @brief 回傳各分段完整度的乘積。
	double value() const
	{
		return integrity_;
	}

private:
	/// @brief 重新計算各分段完整度的乘積。
	void refresh()
	{
		integrity_ = 1.0;
		for (double segment : segments_)
		{
			integrity_ *= segment;
		}
	}

	std::array<double, SegmentCount> segments_;
	double integrity_ = 1.0;
};
}
