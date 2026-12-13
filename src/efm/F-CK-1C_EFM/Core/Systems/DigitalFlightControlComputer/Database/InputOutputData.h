#pragma once

#include "../../../Contracts/AircraftData.h"

namespace Core::Systems::Dflcc
{
/// @brief DFLCC 從 Pipeline 取得的飛控輸入。
struct FlightControlInputs
{
	FlightControlObservation observation; ///< 飛行狀態觀測值。
	PilotControlSignal pilot_control; ///< 正規化三軸操縱與配平輸入。
	LandingGearData landing_gear; ///< 起落架、煞車與接地資訊。
	FlightControlActuatorState actuator; ///< 舵面位置、速率及限制狀態。
};

/// @brief 由 ControlLaws 產生並交由 Pipeline 發布的舵面需求。
struct FlightControlOutputs
{
	FlightControlActuatorCommand actuator_command; ///< 三軸舵面位置需求，範圍為 [-1, 1]。
};

/// @brief DFLCC 與 Pipeline 交換飛控輸入及舵面需求的分區。
struct InputOutputData
{
	FlightControlInputs input; ///< 最後一次取樣的飛控輸入。
	FlightControlOutputs output; ///< 最後一次映射的舵面需求。
};
}
