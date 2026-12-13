#pragma once

#include "FlightControlActuationSystemConfig.h"
#include "../../Contracts/AircraftData.h"

namespace Systems
{
/// @brief 單軸位置需求經速率限制後的中間角度與舵面實際角度。
struct FlightControlAxisModelState
{
	double rate_limited_position_rad = 0.0;
	double position_rad = 0.0;
};

struct FlightControlAxisStepInput
{
	double target_position_rad = 0.0;
	double dt_s = 0.0;
};

/// @brief 單軸更新後的模型狀態與對外發布的舵面回饋。
struct FlightControlAxisStepResult
{
	FlightControlAxisModelState model_state;
	Core::FlightControlSurfaceState surface_state;
};

/// @brief 依目前狀態、軸限制、目標弧度及步長推進致動器，回傳新狀態與舵面回饋。
FlightControlAxisStepResult update_flight_control_axis(const FlightControlAxisModelState& current,
                                                       const Core::Systems::FlightControlAxisConfig& config,
                                                       const FlightControlAxisStepInput& input);
}
