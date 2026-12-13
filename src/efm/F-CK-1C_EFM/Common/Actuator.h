#pragma once

namespace Common
{
struct ActuatorInput
{
	double target = 0.0;
	double down_speed = 0.0;
	double up_speed = 0.0;
};

/// @brief 以目前值和雙向增量計算致動器的下一個值，抵達目標時回傳目標。
/// @param value 目前致動器位置。
/// @param input 目標位置及每次更新的上移與下移增量。
inline double actuator(double value, const ActuatorInput& input)
{
	// 按上移增量接近目標
	if ((value + input.up_speed) < input.target)
	{
		return value + input.up_speed;
	}

	// 按下移增量接近目標
	if ((value + input.down_speed) > input.target)
	{
		return value + input.down_speed;
	}
	return input.target;
}
}
