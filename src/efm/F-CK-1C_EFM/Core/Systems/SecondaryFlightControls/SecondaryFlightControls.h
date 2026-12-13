#pragma once

#include "SecondaryFlightControlModel.h"
#include "../System.h"
#include "../../Contracts/AircraftData.h"

namespace Core
{
namespace Systems
{
class SecondaryFlightControls final : public System
{
public:
	/// @brief 依起始模式設定襟翼及前緣縫翼，並彙整初始位置。
	explicit SecondaryFlightControls(StartMode start_mode);

	/// @brief 在設定介面登錄觀測、起落架輸入及次要舵面輸出。
	void setup(SystemSetup& setup) override;
	/// @brief 以真空速與起落架位置更新舵面，將位置寫入輸出。
	void step(const SystemStepContext& context, const AircraftDataView& aircraft, SystemResult& result) override;

	/// @brief 依真空速與起落架位置推進次要飛行操縱面，回傳位置。
	const SecondaryControlPosition& step(double true_airspeed_mps, double gear_position_normalized);
	/// @brief 依指令識別碼調整空氣煞車或襟翼模式。
	void handle_command(const Command& command);
	/// @brief 取得各次要飛行操縱面的最近位置。
	const SecondaryControlPosition& position() const;

private:
	/// @brief 在系統設定介面登錄空氣煞車與襟翼指令。
	void register_commands(SystemSetup& setup);
	/// @brief 彙整襟翼、前緣縫翼與空氣煞車的正規化位置。
	void refresh_position();

	::Systems::AirframeDeviceState devices_;
	SecondaryControlPosition position_;
};
}
}
