#pragma once

#include "../System.h"
#include "../../Contracts/AircraftData.h"

namespace Core
{
namespace Systems
{
class PropulsionDiagnostics final : public System
{
public:
	/// @brief 在系統設定介面登錄推力切斷測試的遙測、狀態輸出與指令。
	void setup(SystemSetup& setup) override;
	/// @brief 在排定時間發布推力切斷測試狀態及除錯遙測。
	void step(const SystemStepContext& context, const AircraftDataView& aircraft, SystemResult& result) override;
	/// @brief 依按下的測試指令切換推力切斷意圖。
	void handle_command(const Command& command);
	/// @brief 取得目前的推力切斷測試意圖。
	const PropulsionTestIntent& intent() const;

private:
	PropulsionTestIntent intent_;
	DebugTelemetryChannel<bool> thrust_cut_debug_;
};
}
}
