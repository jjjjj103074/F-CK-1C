#include "ExecutiveTables.h"

#include <algorithm>

namespace Core::Systems::Dflcc
{
ExecutiveTask::ExecutiveTask(const TaskDefinition& definition)
    : definition(definition),
      state{ 0, definition.frequency.tick_time(1) }
{
}

std::chrono::nanoseconds ExecutiveTask::time_until_next(std::chrono::nanoseconds reference_time) const
{
	// 驗證查詢時間為非負值
	if (reference_time < std::chrono::nanoseconds::zero())
	{
		throw std::invalid_argument("DFLCC task query time must not be negative.");
	}

	// 計算距離到期的時間，逾期時回傳負值
	return state.next_due - reference_time;
}

void ExecutiveTables::initialize(std::initializer_list<TaskDefinition> definitions)
{
	// 拒絕重複建立任務表
	if (initialized_)
	{
		throw std::logic_error("DFLCC executive tables are already initialized.");
	}

	// 準備任務表
	std::vector<ExecutiveTask> initial;
	initial.reserve(definitions.size());

	// 逐列驗證並建立排程任務
	for (const TaskDefinition& definition : definitions)
	{
		// 驗證任務的識別碼與執行入口
		if (definition.id.empty() || !definition.step_)
		{
			throw std::invalid_argument("DFLCC task definition is incomplete.");
		}

		// 拒絕重複的任務識別碼
		const bool duplicate = std::any_of(initial.begin(),
		                                   initial.end(),
		                                   [&definition](const ExecutiveTask& task)
		                                   {
			                                   return task.definition.id == definition.id;
		                                   });
		if (duplicate)
		{
			throw std::invalid_argument("Duplicate DFLCC task ID: " + definition.id);
		}

		// 建立含首次到期時間的任務列
		initial.emplace_back(definition);
	}

	// 全部任務列驗證完成後才採用新表
	tasks_.swap(initial);
	initialized_ = true;
}

const std::vector<ExecutiveTask>& ExecutiveTables::tasks() const noexcept
{
	return tasks_;
}

const ExecutiveSchedulerState& ExecutiveTables::scheduler_state() const noexcept
{
	return scheduler_state_;
}
}
