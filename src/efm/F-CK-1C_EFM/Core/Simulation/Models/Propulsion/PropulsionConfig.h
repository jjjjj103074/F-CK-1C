#pragma once

#include "../../../../Common/Vec3.h"

#include <vector>

namespace Core
{
namespace Simulation
{
struct PropulsionConfig
{
	std::vector<double> mach_table;
	std::vector<double> max_thrust_table_n;
	double afterburner_thrust_factor = 1.0;
	Common::Vec3 left_engine_position_body_m;
	Common::Vec3 right_engine_position_body_m;
};

/// @brief 驗證馬赫節點、推力查表、後燃倍率與引擎作用點，配置無效時拋出 std::invalid_argument。
void validate_propulsion_config(const PropulsionConfig& config);
/// @brief 回傳此模擬模型的 F-CK-1C 固定設定。
const PropulsionConfig& fck1c_propulsion_config();
/// @brief 以模擬參考馬赫數查表並回傳航艦起飛判斷的推力（N）。
double fck1c_carrier_launch_reference_thrust_n();
}
}
