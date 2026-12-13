#pragma once

#include "../../Common/Clamp.h"
#include "../../Common/Units.h"
#include "../../Common/Vec3.h"
#include "../Contracts/AircraftData.h"
#include "../Contracts/FrameContracts.h"
#include <cmath>

namespace Core
{
inline constexpr double kStandardGravityMps2 = 9.81;
inline constexpr double kEngineAltitudeReferenceM = 30000.0;
inline constexpr double kEngineAltitudeExponent = 0.3;
inline constexpr double kMinimumEngineAltitudeFactor = 0.1;
inline constexpr double kSeaLevelAirDensityKgM3 = 1.225;
inline constexpr double kDynamicPressureCoefficient = 0.5;

struct AircraftState
{
	Common::Vec3 wind_world_mps;
	Common::Vec3 velocity_world_mps;
	Common::Vec3 velocity_body_mps;
	Common::Vec3 angular_velocity_world_rad_s;
	Common::Vec3 airspeed_world_mps;
	Common::Vec3 center_of_mass_body_m;

	double mass_kg = 9000.0;
	double atmosphere_density_kg_m3 = kSeaLevelAirDensityKgM3;
	double altitude_asl_m = 0.0;
	double altitude_agl_m = 0.0;
	double surface_height_m = 0.0;
	double surface_height_with_objects_m = 0.0;
	unsigned surface_type = 0;
	double position_world_z_m = 0.0;
	double true_airspeed_mps = 0.0;
	double speed_of_sound_mps = 320.0;
	double mach = 0.0;
	double engine_altitude_factor = 1.0;

	double angle_of_attack_rad = 0.0;
	double angle_of_attack_deg = 0.0;
	double angle_of_slide_rad = 0.0;
	double angle_of_slide_deg = 0.0;
	double normal_acceleration_g = 0.0;
	double atmosphere_temperature_k = 273.0;

	double pitch_rad = 0.0;
	double pitch_rate_rad_s = 0.0;
	double roll_rad = 0.0;
	double roll_rate_rad_s = 0.0;
	double world_yaw_rad = 0.0;
	double yaw_rate_rad_s = 0.0;
};

/// @brief 更新大氣觀測及由海拔推得的推進高度因子。
inline void set_atmosphere(AircraftState& state, const AtmosphereInput& input)
{
	state.wind_world_mps = input.wind_world_mps;
	state.atmosphere_density_kg_m3 = input.density_kg_m3;
	state.speed_of_sound_mps = input.speed_of_sound_mps;
	state.altitude_asl_m = input.altitude_asl_m;

	// 計算推進高度因子
	state.engine_altitude_factor =
	    Common::limit(std::pow(1.0 - (input.altitude_asl_m / kEngineAltitudeReferenceM), kEngineAltitudeExponent),
	                  kMinimumEngineAltitudeFactor,
	                  1.0);

	// 保存大氣溫度
	state.atmosphere_temperature_k = input.temperature_k;
}

/// @brief 更新地表高度、類型及離地高度。
inline void set_surface(AircraftState& state, const SurfaceInput& input)
{
	state.surface_height_m = input.surface_height_m;
	state.surface_height_with_objects_m = input.surface_height_with_objects_m;
	state.surface_type = input.surface_type;
	state.altitude_agl_m = state.altitude_asl_m - input.surface_height_m;
}

/// @brief 更新質量（kg）與機體軸質心位置（m）。
inline void set_mass_state(AircraftState& state, const MassStateInput& input)
{
	state.mass_kg = input.mass_kg;
	state.center_of_mass_body_m = input.center_of_mass_body_m;
}

/// @brief 更新世界座標的線速度、角速度與 Z 軸位置。
inline void set_world_kinematics(AircraftState& state, const WorldKinematicsInput& input)
{
	state.velocity_world_mps = input.velocity_world_mps;
	state.angular_velocity_world_rad_s = input.angular_velocity_world_rad_s;
	state.position_world_z_m = input.position_world_m.z;
}

/// @brief 更新機體軸速度、氣流角、姿態與角速率。
inline void set_body_kinematics(AircraftState& state, const BodyKinematicsInput& input)
{
	state.velocity_body_mps = input.velocity_body_mps;

	// 整理氣流角與法向加速度
	state.angle_of_attack_rad = input.angle_of_attack_rad;
	state.angle_of_attack_deg = Common::deg(input.angle_of_attack_rad);
	state.angle_of_slide_rad = input.angle_of_slide_rad;
	state.angle_of_slide_deg = Common::deg(input.angle_of_slide_rad);
	state.normal_acceleration_g = (input.acceleration_body_mps2.y / kStandardGravityMps2) + 1.0;

	// 複製姿態角與各軸角速率
	state.pitch_rad = input.pitch_rad;
	state.roll_rad = input.roll_rad;
	state.world_yaw_rad = input.world_yaw_rad;
	state.roll_rate_rad_s = input.angular.roll_rate_rad_s;
	state.pitch_rate_rad_s = input.angular.pitch_rate_rad_s;
	state.yaw_rate_rad_s = input.angular.yaw_rate_rad_s;
}

/// @brief 由世界線速度與風速計算空速向量、真空速及馬赫數。
inline void update_airspeed(AircraftState& state)
{
	// 從世界線速度扣除世界風速
	state.airspeed_world_mps.x = state.velocity_world_mps.x - state.wind_world_mps.x;
	state.airspeed_world_mps.y = state.velocity_world_mps.y - state.wind_world_mps.y;
	state.airspeed_world_mps.z = state.velocity_world_mps.z - state.wind_world_mps.z;

	// 計算真空速與馬赫數
	state.true_airspeed_mps = std::sqrt(state.airspeed_world_mps.x * state.airspeed_world_mps.x +
	                                    state.airspeed_world_mps.y * state.airspeed_world_mps.y +
	                                    state.airspeed_world_mps.z * state.airspeed_world_mps.z);
	state.mach = state.true_airspeed_mps / state.speed_of_sound_mps;
}

/// @brief 回傳世界 X/Z 速度合成的水平地速（m/s）。
inline double ground_speed_mps(const AircraftState& state)
{
	return std::sqrt(state.velocity_world_mps.x * state.velocity_world_mps.x +
	                 state.velocity_world_mps.z * state.velocity_world_mps.z);
}

/// @brief 依大氣密度修正真空速並回傳顯示空速（m/s）。
inline double indicated_airspeed_mps(const AircraftState& state)
{
	return state.true_airspeed_mps * std::sqrt(state.atmosphere_density_kg_m3 / kSeaLevelAirDensityKgM3);
}

/// @brief 從保存的飛機狀態組合可供系統讀取的觀測快照。
inline AircraftObservation make_aircraft_observation(const AircraftState& state)
{
	return { state.altitude_asl_m,
		     state.altitude_agl_m,
		     state.atmosphere_density_kg_m3,
		     state.true_airspeed_mps,
		     ground_speed_mps(state),
		     indicated_airspeed_mps(state),
		     state.velocity_world_mps.y,
		     state.mach,
		     kDynamicPressureCoefficient * state.atmosphere_density_kg_m3 * state.true_airspeed_mps *
		         state.true_airspeed_mps,
		     state.normal_acceleration_g,
		     state.angle_of_attack_deg,
		     state.angle_of_slide_deg,
		     state.world_yaw_rad,
		     state.roll_rad,
		     state.pitch_rad,
		     state.roll_rate_rad_s,
		     state.pitch_rate_rad_s,
		     state.yaw_rate_rad_s };
}

/// @brief 只更新輸入中標記為可用的各類飛機觀測。
inline void apply_aircraft_observations(AircraftState& state, const FrameInput& input)
{
	// 以大氣與地表觀測更新高度
	if (input.availability.atmosphere)
	{
		set_atmosphere(state, input.atmosphere);
	}
	if (input.availability.surface)
	{
		set_surface(state, input.surface);
	}

	// 更新質量與質心
	if (input.availability.mass)
	{
		set_mass_state(state, input.mass);
	}

	// 更新世界與機體的運動資料
	if (input.availability.world_kinematics)
	{
		set_world_kinematics(state, input.world_kinematics);
	}
	if (input.availability.body_kinematics)
	{
		set_body_kinematics(state, input.body_kinematics);
	}
}
}
