#include "Executive.h"

#include "../AmuxProcessor/AmuxProcessor.h"
#include "../ControlLaws/ControlLaws.h"
#include "../FailureManager/FailureManager.h"
#include "../SelectorMonitor/SelectorMonitor.h"
#include "../SystemMonitor/SystemMonitor.h"

#include <limits>
#include <stdexcept>

namespace Core::Systems::Dflcc
{
Executive::Executive(ExecutiveTables& tables,
                     AmuxProcessor& amux_processor,
                     SystemMonitor& system_monitor,
                     SelectorMonitor& selector_monitor,
                     FailureManager& failure_manager,
                     ControlLaws& control_laws)
    : Executive(tables,
                { // 同時到期任務的執行順序
                  { "amux_processor.step", TaskFrequency(64), amux_processor, &AmuxProcessor::step },
                  { "system_monitor.step", TaskFrequency(64), system_monitor, &SystemMonitor::step },
                  { "selector_monitor.step", TaskFrequency(64), selector_monitor, &SelectorMonitor::step },
                  { "failure_manager.step", TaskFrequency(64), failure_manager, &FailureManager::step },
                  { "control_laws.step", TaskFrequency(64), control_laws, &ControlLaws::step } })
{
}

Executive::Executive(ExecutiveTables& tables, std::initializer_list<TaskDefinition> definitions)
    : tables_(tables)
{
	tables_.initialize(definitions);
}

void Executive::start()
{
	// 拒絕重複啟動
	if (tables_.scheduler_state_.started)
	{
		throw std::logic_error("DFLCC executive is already started.");
	}

	// 啟用任務排程
	tables_.scheduler_state_.started = true;
}

ExecutiveTask* Executive::find_next_due(std::chrono::nanoseconds target_time)
{
	ExecutiveTask* due = nullptr;

	// 按到期時間與任務表列順序選擇任務
	for (ExecutiveTask& task : tables_.tasks_)
	{
		if (task.state.next_due <= target_time && (due == nullptr || task.state.next_due < due->state.next_due))
		{
			due = &task;
		}
	}
	return due;
}

void Executive::step(std::chrono::nanoseconds target_time)
{
	// 確認排程已啟用
	if (!tables_.scheduler_state_.started)
	{
		throw std::logic_error("DFLCC executive has not been started.");
	}

	// 拒絕早於已完成時間的排程請求
	if (target_time < tables_.scheduler_state_.advanced_through)
	{
		throw std::invalid_argument("DFLCC executive time must not move backwards.");
	}

	// 依到期順序補跑任務
	while (ExecutiveTask* task = find_next_due(target_time))
	{
		const TaskDefinition& definition = task->definition;
		TaskRuntimeState& state = task->state;

		// 驗證週期次數並計算下次到期時間
		if (state.completed_ticks >= (std::numeric_limits<std::uint64_t>::max)() - 1)
		{
			throw std::overflow_error("DFLCC task invocation count exceeded its range.");
		}
		const std::chrono::nanoseconds following_due_time = definition.frequency.tick_time(state.completed_ticks + 2);

		// 執行到期任務
		definition.step_(state.next_due, definition.frequency.period_s());

		// 記錄完成次數與下次到期時間
		++state.completed_ticks;
		state.next_due = following_due_time;
	}

	// 記錄已完成推進的目標時間
	tables_.scheduler_state_.advanced_through = target_time;
}
}
