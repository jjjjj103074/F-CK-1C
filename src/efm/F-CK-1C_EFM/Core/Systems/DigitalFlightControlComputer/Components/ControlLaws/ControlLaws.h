#pragma once

#include <chrono>

namespace Core::Systems::Dflcc
{
struct InputOutputData;
struct ControlLawData;
struct SystemStatusTables;

/// @brief 以曲線和增益將三軸操縱輸入映射為正規化舵面位置需求。
class ControlLaws final
{
public:
	/// @brief 綁定資料分區參照，分區的生命週期須涵蓋元件。
	/// @param input_output 操縱輸入與舵面需求分區。
	/// @param control_law 控制律設定與映射狀態分區。
	/// @param system_status 系統狀態分區，僅在建構時綁定。
	ControlLaws(InputOutputData& input_output, ControlLawData& control_law, const SystemStatusTables& system_status);

	/// @brief 依各軸的曲線與增益計算舵面需求，寫入限幅前需求與限幅狀態。
	/// @param scheduled_time 預定執行的絕對模擬時間，目前未使用。
	/// @param dt_s 任務週期（秒），目前未使用。
	void step(std::chrono::nanoseconds scheduled_time, double dt_s);

private:
	InputOutputData& input_output_;
	ControlLawData& control_law_;
	const SystemStatusTables& system_status_;
};
}
