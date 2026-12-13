#pragma once

#include "Common/Actuator.h"
#include "Common/Clamp.h"
#include "Common/Units.h"

namespace Systems
{
inline constexpr double kFlapsFullyExtendedSpeedMps = 240.0 * Common::kMetersPerSecondPerKnot;
inline constexpr double kFlapsFullyRetractedSpeedMps = 450.0 * Common::kMetersPerSecondPerKnot;

enum FlapMode
{
	FLAP_MODE_UP = 0,
	FLAP_MODE_AUTO = 1,
	FLAP_MODE_DOWN = 2
};

struct AirframeDeviceState
{
	bool airbrake_switch = false;
	double airbrake_position_normalized = 0.0;
	FlapMode flap_mode = FLAP_MODE_UP;
	double flaps_position_normalized = 0.0;
	double slats_position_normalized = 0.0;
};

struct AirframeDeviceUpdateInput
{
	double true_airspeed_mps = 0.0;
	double gear_position_normalized = 0.0;
};

/// @brief 反轉空氣煞車開關。
inline void toggle_airbrake(AirframeDeviceState& devices)
{
	devices.airbrake_switch = !devices.airbrake_switch;
}

/// @brief 設定空氣煞車開關。
inline void set_airbrake(AirframeDeviceState& devices, bool enabled)
{
	devices.airbrake_switch = enabled;
}

/// @brief 向下模式切回向上，其餘模式切至向下。
inline void toggle_flap_mode(AirframeDeviceState& devices)
{
	devices.flap_mode = (devices.flap_mode == FLAP_MODE_DOWN) ? FLAP_MODE_UP : FLAP_MODE_DOWN;
}

/// @brief 將襟翼模式設為指定值。
inline void set_flap_mode(AirframeDeviceState& devices, FlapMode mode)
{
	devices.flap_mode = mode;
}

/// @brief 將熱地面起始的襟翼模式設為向下，放下襟翼及前緣縫翼。
inline void configure_hot_ground_start_devices(AirframeDeviceState& devices)
{
	devices.flap_mode = FLAP_MODE_DOWN;
	devices.flaps_position_normalized = 1.0;
	devices.slats_position_normalized = 1.0;
}

/// @brief 依襟翼模式、起落架及真空速回傳正規化襟翼目標。
inline double compute_flap_target(const AirframeDeviceState& devices, const AirframeDeviceUpdateInput& input)
{
	// 強制向下時套用全展開目標
	if (devices.flap_mode == FLAP_MODE_DOWN)
	{
		return 1.0;
	}

	// 自動模式視起落架與空速決定展開量
	if (devices.flap_mode == FLAP_MODE_AUTO)
	{
		if (input.gear_position_normalized > 0.5 || input.true_airspeed_mps <= kFlapsFullyExtendedSpeedMps)
		{
			return 1.0;
		}
		if (input.true_airspeed_mps >= kFlapsFullyRetractedSpeedMps)
		{
			return 0.0;
		}

		// 在空速上下界之間線性減少展開量
		return 1.0 - ((input.true_airspeed_mps - kFlapsFullyExtendedSpeedMps) /
		              (kFlapsFullyRetractedSpeedMps - kFlapsFullyExtendedSpeedMps));
	}

	return 0.0;
}

/// @brief 依開關、真空速及起落架位置推進空氣煞車、襟翼與縫翼。
inline void update_airframe_device_positions(AirframeDeviceState& devices, const AirframeDeviceUpdateInput& input)
{
	// 依開關狀態進給空氣煞車
	devices.airbrake_position_normalized = Common::limit(
	    Common::actuator(devices.airbrake_position_normalized, { devices.airbrake_switch ? 1.0 : 0.0, -0.003, 0.004 }),
	    0.0,
	    1.0);

	// 依共用目標進給襟翼與前緣縫翼
	const double flap_target = compute_flap_target(devices, input);
	devices.flaps_position_normalized =
	    Common::limit(Common::actuator(devices.flaps_position_normalized, { flap_target, -0.002, 0.002 }), 0.0, 1.0);
	devices.slats_position_normalized =
	    Common::limit(Common::actuator(devices.slats_position_normalized, { flap_target, -0.003, 0.003 }), 0.0, 1.0);
}
}
