#pragma once

#include "Common/Actuator.h"
#include "Common/Clamp.h"
#include "Common/Units.h"
#include <array>
#include <cmath>

namespace Systems
{
static const unsigned kLandingGearWheelCount = 3;
inline constexpr double kNoseWheelSteeringMaximumAirspeedMps = 70.0;
inline constexpr double kNoseWheelSteeringScale = 0.75;
inline constexpr double kWheelSpinGearPositionThresholdNormalized = 0.2;
inline constexpr double kWheelSpinAltitudeThresholdM = 2.5;
inline constexpr double kMinimumWheelCircumferenceM = 1e-6;

struct WheelState
{
	double brake = 0.0;
	double brake_left = 0.0;
	double brake_right = 0.0;
	double spin[kLandingGearWheelCount] = { 0.0, 0.0, 0.0 };
	double nose_steering = 0.0;
	bool nose_turn_enabled = true;
};

struct LandingGearSystemState
{
	bool switch_down = false;
	double position_normalized = 0.0;
	WheelState wheels;
};

struct WheelSpinInput
{
	double ground_speed_mps = 0.0;
	double dt_s = 0.0;
	double altitude_agl_m = 0.0;
	std::array<double, kLandingGearWheelCount> wheel_radius_m = {};
};

/// @brief 反轉起落架手柄的收放狀態。
inline void toggle_gear(LandingGearSystemState& landing_gear)
{
	landing_gear.switch_down = !landing_gear.switch_down;
}

/// @brief 設定起落架手柄，down 為真表示放下。
inline void set_gear(LandingGearSystemState& landing_gear, bool down)
{
	landing_gear.switch_down = down;
}

/// @brief 朝手柄所指定的收起或放下位置推進起落架。
inline void update_gear_position(LandingGearSystemState& landing_gear)
{
	landing_gear.position_normalized = Common::limit(
	    Common::actuator(landing_gear.position_normalized, { landing_gear.switch_down ? 1.0 : 0.0, -0.001, 0.001 }),
	    0.0,
	    1.0);
}

/// @brief 將共同與左右輪煞車量歸零。
inline void reset_wheel_brakes(WheelState& wheels)
{
	wheels.brake = 0.0;
	wheels.brake_left = 0.0;
	wheels.brake_right = 0.0;
}

/// @brief 將各輪旋轉相位與鼻輪轉向量歸零。
inline void reset_wheel_spin(WheelState& wheels)
{
	for (unsigned i = 0; i < kLandingGearWheelCount; ++i)
	{
		wheels.spin[i] = 0.0;
	}
	wheels.nose_steering = 0.0;
}

/// @brief 依轉向開關、起落架位置、真空速及偏航輸入回傳鼻輪轉向目標。
inline double compute_nose_wheel_steering(const LandingGearSystemState& landing_gear,
                                          double true_airspeed_mps,
                                          double yaw_input_normalized)
{
	// 停用轉向時回傳中立位置
	if (!landing_gear.wheels.nose_turn_enabled || landing_gear.position_normalized <= 0.5 ||
	    true_airspeed_mps >= kNoseWheelSteeringMaximumAirspeedMps)
	{
		return 0.0;
	}

	return -Common::limit(yaw_input_normalized, -1.0, 1.0) * kNoseWheelSteeringScale;
}

/// @brief 朝正規化目標限速更新鼻輪角度比例。
inline void update_nose_wheel_steering(WheelState& wheels, double target_steering_normalized)
{
	wheels.nose_steering =
	    Common::limit(Common::actuator(wheels.nose_steering, { target_steering_normalized, -0.06, 0.06 }), -1.0, 1.0);
}

/// @brief 以地速、有效輪胎半徑與步長推進各輪的 [0, 1) 旋轉相位。
inline void update_wheel_spin(WheelState& wheels, double gear_position_normalized, const WheelSpinInput& input)
{
	// 依起落架位置與離地高度決定相位是否前進
	const double spin_enable = ((gear_position_normalized > kWheelSpinGearPositionThresholdNormalized) &&
	                            (input.altitude_agl_m < kWheelSpinAltitudeThresholdM))
	                               ? 1.0
	                               : 0.0;

	// 更新各輪相位
	for (unsigned i = 0; i < kLandingGearWheelCount; ++i)
	{
		// 以輪胎半徑換算有效周長
		const double wheel_circumference_m = 2.0 * Common::kPi * input.wheel_radius_m[i];
		if (wheel_circumference_m <= kMinimumWheelCircumferenceM)
		{
			continue;
		}

		// 將行進距離換算為循環相位
		wheels.spin[i] =
		    std::fmod(wheels.spin[i] + (input.ground_speed_mps / wheel_circumference_m) * input.dt_s * spin_enable,
		              1.0);
		if (wheels.spin[i] < 0.0)
		{
			wheels.spin[i] += 1.0;
		}
	}
}

/// @brief 把共同煞車量套用到左右輪。
inline void set_brake_axis(WheelState& wheels, double value)
{
	wheels.brake = value;
	wheels.brake_left = wheels.brake;
	wheels.brake_right = wheels.brake;
}

/// @brief 設定左輪煞車量並更新雙輪平均煞車量。
inline void set_left_brake(WheelState& wheels, double value)
{
	wheels.brake_left = value;
	wheels.brake = (wheels.brake_left + wheels.brake_right) * 0.5;
}

/// @brief 設定右輪煞車量並更新雙輪平均煞車量。
inline void set_right_brake(WheelState& wheels, double value)
{
	wheels.brake_right = value;
	wheels.brake = (wheels.brake_left + wheels.brake_right) * 0.5;
}

/// @brief 設定鼻輪轉向是否啟用。
inline void set_nose_turn_enabled(WheelState& wheels, bool enabled)
{
	wheels.nose_turn_enabled = enabled;
}

/// @brief 收到按下的指令時反轉鼻輪轉向開關。
inline void toggle_nose_turn_enabled(WheelState& wheels, bool command_pressed)
{
	if (command_pressed)
	{
		wheels.nose_turn_enabled = !wheels.nose_turn_enabled;
	}
}

/// @brief 將裝置煞車值換算為 [0, 1] 的煞車量。
inline double normalize_brake_axis(double raw_value)
{
	if (raw_value < 0.0)
	{
		return Common::limit((raw_value + 1.0) * 0.5, 0.0, 1.0);
	}
	return Common::limit(raw_value, 0.0, 1.0);
}

/// @brief 清除各輪煞車、旋轉相位與鼻輪轉向狀態。
inline void reset_wheels(WheelState& wheels)
{
	reset_wheel_brakes(wheels);
	reset_wheel_spin(wheels);
}

/// @brief 將地面起始狀態設為起落架放下且鼻輪轉向啟用。
inline void configure_ground_start_landing_gear(LandingGearSystemState& landing_gear)
{
	reset_wheels(landing_gear.wheels);
	landing_gear.switch_down = true;
	landing_gear.position_normalized = 1.0;
	landing_gear.wheels.nose_turn_enabled = true;
}

/// @brief 將空中起始狀態設為起落架收起且鼻輪轉向停用。
inline void configure_air_start_landing_gear(LandingGearSystemState& landing_gear)
{
	reset_wheels(landing_gear.wheels);
	landing_gear.switch_down = false;
	landing_gear.position_normalized = 0.0;
	landing_gear.wheels.nose_turn_enabled = false;
}

/// @brief 停用鼻輪轉向，保留其餘起落架狀態。
inline void configure_release_landing_gear(LandingGearSystemState& landing_gear)
{
	landing_gear.wheels.nose_turn_enabled = false;
}
}
