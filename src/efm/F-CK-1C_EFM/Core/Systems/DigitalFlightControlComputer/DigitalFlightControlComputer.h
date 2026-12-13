#pragma once

#include "../System.h"
#include "Components/AmuxProcessor/AmuxProcessor.h"
#include "Components/ControlLaws/ControlLaws.h"
#include "Components/Executive/Executive.h"
#include "Components/FailureManager/FailureManager.h"
#include "Components/SelectorMonitor/SelectorMonitor.h"
#include "Components/StartupAndRestart/StartupAndRestart.h"
#include "Components/SystemMonitor/SystemMonitor.h"
#include "Database/AmuxData.h"
#include "Database/ControlLawData.h"
#include "Database/ExecutiveTables.h"
#include "Database/InputOutputData.h"
#include "Database/SystemStatusTables.h"

namespace Core::Systems
{
/// @brief 組裝數位飛控電腦（DFLCC），依 Pipeline 的模擬時間排程內部任務並發布舵面需求與狀態快照。
class DigitalFlightControlComputer final : public System
{
public:
	/// @brief 組裝內部資料庫與元件，經啟動元件啟用固定任務表。
	DigitalFlightControlComputer();

	// 保持資料庫參照與任務綁定所需的固定地址
	DigitalFlightControlComputer(const DigitalFlightControlComputer&) = delete;
	DigitalFlightControlComputer& operator=(const DigitalFlightControlComputer&) = delete;
	DigitalFlightControlComputer(DigitalFlightControlComputer&&) = delete;
	DigitalFlightControlComputer& operator=(DigitalFlightControlComputer&&) = delete;

	/// @brief 設定模擬供電狀態，控制週期更新是否執行。
	/// @param powered 是否有電。
	void set_powered(bool powered) noexcept;

	/// @brief 查詢模擬供電狀態，有電時回傳 true。
	bool powered() const noexcept;

	/// @brief 向 Pipeline 登記外層更新頻率、輸入依賴與輸出初值。
	/// @param setup 系統宣告介面。
	void setup(SystemSetup& setup) override;

	/// @brief 有電時以最新輸入補跑到期任務，並發布舵面需求與狀態快照。
	/// @param context 外層更新的預定模擬時間。
	/// @param aircraft 飛機資料快照。
	/// @param result Pipeline 的輸出發布介面。
	void step(const SystemStepContext& context, const AircraftDataView& aircraft, SystemResult& result) override;

private:
	bool powered_ = true; ///< 模擬供電狀態。

	/// @brief 將飛機資料快照中的已登記輸入複製至內部輸入分區。
	void read_inputs(const AircraftDataView& aircraft);

	/// @brief 透過 result 向 Pipeline 發布正規化舵面需求、自動飛行與飛控狀態快照。
	void publish_outputs(SystemResult& result) const;

	// 先宣告資料庫，使其生命週期涵蓋持有參照的元件
	Dflcc::ExecutiveTables executive_tables_;
	Dflcc::ControlLawData control_law_data_;
	Dflcc::InputOutputData input_output_data_;
	Dflcc::SystemStatusTables system_status_tables_;
	Dflcc::AmuxData amux_data_;

	Dflcc::AmuxProcessor amux_processor_;
	Dflcc::SystemMonitor system_monitor_;
	Dflcc::SelectorMonitor selector_monitor_;
	Dflcc::FailureManager failure_manager_;
	Dflcc::ControlLaws control_laws_;
	Dflcc::Executive executive_;
	Dflcc::StartupAndRestart startup_and_restart_;
};
}
