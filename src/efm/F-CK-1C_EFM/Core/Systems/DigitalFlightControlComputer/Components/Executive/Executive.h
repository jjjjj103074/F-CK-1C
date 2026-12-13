#pragma once

#include "../../Database/ExecutiveTables.h"

#include <chrono>

namespace Core::Systems::Dflcc
{
class AmuxProcessor;
class SystemMonitor;
class SelectorMonitor;
class FailureManager;
class ControlLaws;

/// @brief 依絕對模擬時間執行 DFLCC 的單執行緒排程，透過 ExecutiveTables 記錄進度。
class Executive final
{
public:
	/// @brief 在未初始化的排程分區建立固定任務表，綁定五個週期元件。
	/// @param tables DFLCC 持有的排程分區。
	/// @param amux_processor AMUX 處理元件。
	/// @param system_monitor 系統監控元件。
	/// @param selector_monitor 資料選擇監控元件。
	/// @param failure_manager 故障管理元件。
	/// @param control_laws 控制律元件。
	/// 排程分區及元件在排程器的生命週期內須維持有效且地址固定。
	Executive(ExecutiveTables& tables,
	          AmuxProcessor& amux_processor,
	          SystemMonitor& system_monitor,
	          SelectorMonitor& selector_monitor,
	          FailureManager& failure_manager,
	          ControlLaws& control_laws);

	/// @brief 依指定的任務設定及順序建立排程表。
	/// @param tables 排程分區，生命週期須涵蓋排程器。
	/// @param definitions 已綁定入口的任務設定，列順序決定同時到期任務的執行順序。
	/// @throws std::logic_error 分區已初始化。
	/// @throws std::invalid_argument 任務設定無效或名稱重複。
	Executive(ExecutiveTables& tables, std::initializer_list<TaskDefinition> definitions);
	Executive(const Executive&) = delete;
	Executive& operator=(const Executive&) = delete;
	Executive(Executive&&) = delete;
	Executive& operator=(Executive&&) = delete;

	/// @brief 啟用排程，各任務的首次到期時間以模擬第 1 週期為準。
	/// @throws std::logic_error 排程已啟動。
	void start();

	/// @brief 依到期時間補跑所有到期任務，同時到期時依表格順序執行。
	/// @param target_time 單調不減的絕對模擬時間，單位為奈秒。
	/// @throws std::logic_error 排程尚未啟動。
	/// @throws std::invalid_argument 時間為負或向後移動。
	/// @throws std::overflow_error 任務時鐘超出可表示範圍。
	/// 任務例外向呼叫端傳遞，該任務的排程進度保留原值。
	void step(std::chrono::nanoseconds target_time);

private:
	/// @brief 尋找不晚於目標模擬時間且最早到期的任務。同時到期者依任務表順序選取。
	/// @return 可更新的任務列，無到期任務時回傳 nullptr。
	ExecutiveTask* find_next_due(std::chrono::nanoseconds target_time);

	ExecutiveTables& tables_;
};
}
