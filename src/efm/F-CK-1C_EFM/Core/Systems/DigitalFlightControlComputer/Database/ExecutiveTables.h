#pragma once

#include "../Components/Executive/TaskFrequency.h"

#include <chrono>
#include <functional>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Core::Systems::Dflcc
{
class Executive;

/// @brief 任務識別碼、頻率與已綁定的入口。
struct TaskDefinition
{
	std::string id; ///< 排程表內唯一的任務識別碼。
	TaskFrequency frequency;

	/// @brief 驗證任務識別碼及入口，並以指標綁定既有元件。
	/// @tparam Component 提供任務入口的元件型別。
	/// @param id 排程表內唯一的任務識別碼。
	/// @param frequency 任務頻率。
	/// @param component 在排程表使用期間持續存在且地址不變的元件。
	/// @param method 接收預定模擬時間與固定週期的成員函式。
	/// @throws std::invalid_argument 名稱為空或成員函式指標為空。
	template <typename Component>
	TaskDefinition(std::string id,
	               TaskFrequency frequency,
	               Component& component,
	               void (Component::*method)(std::chrono::nanoseconds, double))
	    : id(std::move(id)),
	      frequency(frequency),
	      step_(
	          [target = &component, method](std::chrono::nanoseconds scheduled_time, double dt_s)
	          {
		          (target->*method)(scheduled_time, dt_s);
	          })
	{
		if (this->id.empty() || method == nullptr)
		{
			throw std::invalid_argument("DFLCC task definition is incomplete.");
		}
	}

private:
	std::function<void(std::chrono::nanoseconds, double)> step_; ///< 接收預定時間與固定週期的入口。
	friend class ExecutiveTables;
	friend class Executive;
};

/// @brief 單一任務的執行進度，由 Executive 更新。
struct TaskRuntimeState
{
	std::uint64_t completed_ticks = 0; ///< 成功完成的呼叫次數。
	std::chrono::nanoseconds next_due = {}; ///< 以 completed_ticks + 1 為序號的到期時間。
};

/// @brief 排程表的一列，保存任務的唯讀設定及執行進度。
struct ExecutiveTask
{
	const TaskDefinition definition;
	TaskRuntimeState state;

	/// @brief 保存指定任務設定，將首次到期時間設為第 1 週期的時刻。
	explicit ExecutiveTask(const TaskDefinition& definition);

	/// @brief 回傳下次到期時間與參考時間的差值，負值表示參考時間已超過該任務的到期時間。
	/// @param reference_time 非負的模擬時間。
	/// @throws std::invalid_argument 查詢時間為負。
	std::chrono::nanoseconds time_until_next(std::chrono::nanoseconds reference_time) const;
};

/// @brief 整份排程表的執行狀態。
struct ExecutiveSchedulerState
{
	bool started = false; ///< 排程啟用狀態。
	std::chrono::nanoseconds advanced_through = {}; ///< 已完成推進的外層目標模擬時間。
};

/// @brief 保存單一 DFLCC 的任務表與排程進度，僅供 Executive 寫入。
class ExecutiveTables final
{
public:
	ExecutiveTables() = default;
	ExecutiveTables(const ExecutiveTables&) = delete;
	ExecutiveTables& operator=(const ExecutiveTables&) = delete;
	ExecutiveTables(ExecutiveTables&&) = delete;
	ExecutiveTables& operator=(ExecutiveTables&&) = delete;

	/// @brief 依建立順序回傳唯讀任務列，供查詢設定與執行進度。
	const std::vector<ExecutiveTask>& tasks() const noexcept;

	/// @brief 取得整份排程表的唯讀狀態。
	const ExecutiveSchedulerState& scheduler_state() const noexcept;

private:
	/// @brief 驗證任務設定並依傳入順序建立任務表。
	/// @param definitions 已綁定入口的任務設定。
	/// @throws std::logic_error 此分區已被 Executive 初始化。
	/// @throws std::invalid_argument 名稱為空、入口無效或任務名稱重複。
	void initialize(std::initializer_list<TaskDefinition> definitions);

	std::vector<ExecutiveTask> tasks_;
	ExecutiveSchedulerState scheduler_state_;
	bool initialized_ = false; ///< 任務表是否已完成初始化，包含空表。

	friend class Executive;
};
}
