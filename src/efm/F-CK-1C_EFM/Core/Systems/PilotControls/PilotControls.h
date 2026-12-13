#pragma once

#include "InputModel.h"
#include "../System.h"
#include "../../Contracts/AircraftData.h"

namespace Core
{
namespace Systems
{
class PilotControls final : public System
{
public:
	/// @brief 依起始油門位置初始化左右輸入並彙整操縱訊號。
	explicit PilotControls(const ThrottleLeverSignal& initial_throttle_levers);

	/// @brief 在設定介面登錄操縱輸出及輸入指令。
	void setup(SystemSetup& setup) override;
	/// @brief 按步長更新三軸與油門訊號，在輸出介面發布結果。
	void step(const SystemStepContext& context, const AircraftDataView& aircraft, SystemResult& result) override;
	/// @brief 依指令分派三軸、配平與油門處理，更新輸出訊號。
	void handle_command(const Command& command);

	/// @brief 取得最近彙整的三軸操縱與配平訊號。
	const PilotControlSignal& signal() const;
	/// @brief 取得左右油門桿的正規化訊號。
	const ThrottleLeverSignal& throttle_levers() const;

private:
	/// @brief 在系統設定介面登錄三軸、配平與油門指令。
	void register_commands(SystemSetup& setup);
	/// @brief 依指令識別碼與輸入值更新俯仰或滾轉。
	void handle_pitch_roll_command(const Command& command);
	/// @brief 依指令更新偏航輸入、偏航配平或重設所有軸的配平。
	void handle_yaw_command(const Command& command);
	/// @brief 依指令更新軸式或鍵盤油門輸入。
	void handle_throttle_command(const Command& command);
	/// @brief 將三軸、配平及已解析的左右油門桿狀態彙整至輸出。
	void refresh_signal();

	::Systems::PrimaryControlState primary_controls_;
	::Systems::ThrottleInputState throttle_inputs_;
	PilotControlSignal signal_;
	ThrottleLeverSignal throttle_levers_;
};
}
}
