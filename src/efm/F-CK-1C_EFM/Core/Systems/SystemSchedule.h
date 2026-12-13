#pragma once

#include "System.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace Core
{
namespace Systems
{
/// @brief 系統週期的頻率或時間長度表示。
struct SystemTiming
{
	std::uint32_t update_rate_hz = 0;
	SystemScheduledTime update_period = {};
};

/// @brief 同一到期時間的批次及其中的系統索引。
struct ScheduledSystemBatch
{
	SystemScheduledTime scheduled_time = {};
	std::vector<std::size_t> system_indices;
};

class SystemSchedule final
{
public:
	/// @brief 依週期宣告重建排程，登錄每個系統的首次到期時間。
	void initialize(const std::vector<SystemTiming>& timings);
	/// @brief 判斷是否有不晚於目標時間的待執行批次。
	bool has_due(SystemScheduledTime target_time) const;
	/// @brief 回傳最早到期的批次，沒有待執行批次時擲出例外。
	ScheduledSystemBatch next_due() const;
	/// @brief 完成最早批次，將其中各系統的下一個週期排入隊列。
	void complete_next_due();

private:
	struct PeriodicSystem
	{
		SystemTiming timing;
		std::uint64_t completed_ticks = 0;
	};

	/// @brief 依頻率或週期計算該系統指定次數的絕對到期時間。
	static SystemScheduledTime tick_time(const PeriodicSystem& system, std::uint64_t tick);
	/// @brief 依更新頻率與指定週期次數換算絕對到期時間，取整至奈秒。
	static SystemScheduledTime rate_tick_time(std::uint32_t update_rate_hz, std::uint64_t tick);
	/// @brief 依固定週期與次數算出絕對到期時間，超出範圍時擲出例外。
	static SystemScheduledTime period_tick_time(SystemScheduledTime update_period, std::uint64_t tick);
	/// @brief 依指定系統的完成次數排入下一個到期時間。
	void schedule_next(std::size_t system_index);

	std::vector<PeriodicSystem> systems_;
	std::map<SystemScheduledTime, std::vector<std::size_t>> due_;
};
}
}
