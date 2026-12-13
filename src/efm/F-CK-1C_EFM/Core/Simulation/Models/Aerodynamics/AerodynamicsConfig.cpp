#include "AerodynamicsConfig.h"

#include "../../../../Common/ConfigValidation.h"
#include "../../../../Common/Units.h"

#include <algorithm>
#include <stdexcept>

namespace
{
/// @brief 建立並回傳此模擬模型的固定設定。
Core::Simulation::AerodynamicsConfig make_fck1c_config()
{
	Core::Simulation::AerodynamicsConfig config;
	// 設定幾何尺寸與馬赫上限
	config.wing_area_m2 = 24.26;
	config.wingspan_m = 8.53;
	config.length_m = 14.48;
	config.height_m = 4.7;
	config.mach_max = 1.8;

	// 設定氣動係數與簡易飛行舵面範圍
	config.cy_zero = 0.0001;
	config.cz_beta = -0.016;
	config.cx_gear = 0.012;
	config.cx_airbrake = 0.06;
	config.cx_flap = 0.05;
	config.cx_lift_k = 0.030;
	config.cx_alpha_k = 0.080;
	config.cx_stabilator_per_rad = 0.008 / Common::rad(25.0);
	config.cy_flap = 0.3;
	config.airbrake_pitch_moment_coefficient = 0.003;
	config.easy_flight_stabilator_limit_rad = Common::rad(25.0);
	config.easy_flight_flaperon_limit_rad = Common::rad(22.0);
	config.easy_flight_rudder_limit_rad = Common::rad(30.0);

	// 設定各馬赫節點的查表資料
	config.mach_table = { 0.0, 0.4, 0.6, 0.8, 0.9, 1.5 };
	config.cx_zero_table = { 0.025, 0.025, 0.0272, 0.048, 0.0741, 0.0741 };
	config.cy_alpha_table = { 0.0817, 0.0817, 0.0872, 0.0816, 0.08, 0.08 };
	config.alpha_max_table_deg = { 20.0, 20.0, 20.0, 18.0, 15.0, 10.0 };
	config.cy_max_table = { 1.21, 1.21, 1.26, 0.755, 0.6, 0.6 };
	return config;
}

/// @brief 幾何尺寸及馬赫上限皆為正值時回傳 true。
bool valid_geometry(const Core::Simulation::AerodynamicsConfig& config)
{
	return config.wing_area_m2 > 0.0 && config.wingspan_m > 0.0 && config.length_m > 0.0 && config.height_m > 0.0 &&
	       config.mach_max > 0.0;
}

/// @brief 各氣動係數表的長度均等於馬赫節點數時回傳 true。
bool matching_table_sizes(const Core::Simulation::AerodynamicsConfig& config)
{
	const std::size_t size = config.mach_table.size();
	return config.cx_zero_table.size() == size && config.cy_alpha_table.size() == size &&
	       config.alpha_max_table_deg.size() == size && config.cy_max_table.size() == size;
}

/// @brief 各氣動係數表內容均為有限值時回傳 true。
bool finite_tables(const Core::Simulation::AerodynamicsConfig& config)
{
	return Common::all_finite(config.cx_zero_table) && Common::all_finite(config.cy_alpha_table) &&
	       Common::all_finite(config.alpha_max_table_deg) && Common::all_finite(config.cy_max_table);
}

/// @brief 攻角上限表全為正值時回傳 true。
bool positive_aerodynamic_limits(const Core::Simulation::AerodynamicsConfig& config)
{
	const bool positive_alpha = std::all_of(config.alpha_max_table_deg.begin(),
	                                        config.alpha_max_table_deg.end(),
	                                        [](double value)
	                                        {
		                                        return value > 0.0;
	                                        });
	return positive_alpha;
}
}

namespace Core
{
namespace Simulation
{
void validate_aerodynamics_config(const AerodynamicsConfig& config)
{
	// 驗證純量與簡易飛行舵面限制
	const bool finite_scalars = Common::all_finite({ config.wing_area_m2,
	                                                 config.wingspan_m,
	                                                 config.length_m,
	                                                 config.height_m,
	                                                 config.mach_max,
	                                                 config.cy_zero,
	                                                 config.cz_beta,
	                                                 config.cx_gear,
	                                                 config.cx_airbrake,
	                                                 config.cx_flap,
	                                                 config.cx_lift_k,
	                                                 config.cx_alpha_k,
	                                                 config.cx_stabilator_per_rad,
	                                                 config.cy_flap,
	                                                 config.airbrake_pitch_moment_coefficient,
	                                                 config.easy_flight_stabilator_limit_rad,
	                                                 config.easy_flight_flaperon_limit_rad,
	                                                 config.easy_flight_rudder_limit_rad });
	const bool valid_easy_flight_calibration = config.easy_flight_stabilator_limit_rad > 0.0 &&
	                                           config.easy_flight_flaperon_limit_rad > 0.0 &&
	                                           config.easy_flight_rudder_limit_rad > 0.0;

	// 驗證各氣動係數表與馬赫節點
	const bool valid_tables = Common::finite_strictly_increasing(config.mach_table) && matching_table_sizes(config) &&
	                          finite_tables(config) && positive_aerodynamic_limits(config);
	if (!finite_scalars || !valid_geometry(config) || !valid_tables || !valid_easy_flight_calibration)
	{
		throw std::invalid_argument("AerodynamicsConfig requires positive geometry and complete tables.");
	}
}

const AerodynamicsConfig& fck1c_aerodynamics_config()
{
	static const AerodynamicsConfig config = make_fck1c_config();
	return config;
}
}
}
