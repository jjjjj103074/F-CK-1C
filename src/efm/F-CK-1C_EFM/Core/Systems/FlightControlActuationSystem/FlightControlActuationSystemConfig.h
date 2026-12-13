#pragma once

namespace Core
{
namespace Systems
{
struct FlightControlAxisConfig
{
	double maximum_deflection_rad = 0.0;
	double rate_limit_rad_s = 0.0;
	double lag_time_constant_s = 0.0;
};

struct FlightControlActuationSystemConfig
{
	FlightControlAxisConfig symmetric_stabilator;
	FlightControlAxisConfig differential_flaperon;
	FlightControlAxisConfig rudder;
};

/// @brief 驗證三軸的行程、速率與延遲參數皆為有限正值。
void validate_flight_control_actuation_system_config(const FlightControlActuationSystemConfig& config);
/// @brief 取得本模組的三軸預設致動器設定。
const FlightControlActuationSystemConfig& fck1c_flight_control_actuation_system_config();
}
}
