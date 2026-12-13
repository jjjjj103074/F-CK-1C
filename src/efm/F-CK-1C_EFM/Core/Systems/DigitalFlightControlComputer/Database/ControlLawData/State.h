#pragma once

namespace Core::Systems::Dflcc
{
/// @brief 單軸舵面需求的限幅狀態。
struct AxisMappingState
{
	double demand_before_limit_normalized = 0.0; ///< 套用增益後、限幅前的名義舵面行程比例。
	bool limited = false; ///< 舵面需求是否因 [-1, 1] 限幅而改變。
};

/// @brief 三個操縱軸的直接映射狀態。
struct DirectMappingState
{
	AxisMappingState pitch;
	AxisMappingState roll;
	AxisMappingState yaw;
};

/// @brief 控制律資料分區中的直接映射狀態。
struct ControlLawState
{
	DirectMappingState direct_mapping;
};
}
