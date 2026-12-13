#include "FlightControlActuationSystemConfig.h"

#include "Common/Units.h"

#include <cmath>
#include <stdexcept>

namespace
{
/// @brief 判斷單軸的行程、速率與時間常數是否均為有限正值。
bool valid_axis(const Core::Systems::FlightControlAxisConfig& axis)
{
	return std::isfinite(axis.maximum_deflection_rad) && std::isfinite(axis.rate_limit_rad_s) &&
	       std::isfinite(axis.lag_time_constant_s) && axis.maximum_deflection_rad > 0.0 &&
	       axis.rate_limit_rad_s > 0.0 && axis.lag_time_constant_s > 0.0;
}

/// @brief 建立本模組的三軸行程、速率和延遲設定。
Core::Systems::FlightControlActuationSystemConfig make_fck1c_config()
{
	// 專案採用的致動器模型參數
	return { { Common::rad(25.0), Common::rad(120.0), 0.04 },
		     { Common::rad(22.0), Common::rad(110.0), 0.05 },
		     { Common::rad(30.0), Common::rad(80.0), 0.07 } };
}
}

namespace Core
{
namespace Systems
{
void validate_flight_control_actuation_system_config(const FlightControlActuationSystemConfig& config)
{
	if (!valid_axis(config.symmetric_stabilator) || !valid_axis(config.differential_flaperon) ||
	    !valid_axis(config.rudder))
	{
		throw std::invalid_argument("FlightControlActuationSystemConfig requires positive, "
		                            "finite axis limits and dynamics.");
	}
}

const FlightControlActuationSystemConfig& fck1c_flight_control_actuation_system_config()
{
	static const FlightControlActuationSystemConfig config = make_fck1c_config();
	return config;
}
}
}
