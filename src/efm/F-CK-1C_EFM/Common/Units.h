#pragma once

namespace Common
{
static constexpr double kPi = 3.1415926535897932384626433832795;
static constexpr double kDegPerRad = 57.295779513082320876798154814105;
static constexpr double kMetersPerSecondPerKnot = 0.5144444444444445;
static constexpr double kMetersPerFoot = 0.3048;

/// @brief 將度數換成弧度並回傳。
constexpr double rad(double angle_deg)
{
	return angle_deg / kDegPerRad;
}

/// @brief 將弧度換成度數並回傳。
constexpr double deg(double angle_rad)
{
	return angle_rad * kDegPerRad;
}

/// @brief 將公尺換成英尺並回傳。
constexpr double feet(double metres)
{
	return metres / kMetersPerFoot;
}

/// @brief 將英尺換成公尺並回傳。
constexpr double metres(double feet_value)
{
	return feet_value * kMetersPerFoot;
}
}
