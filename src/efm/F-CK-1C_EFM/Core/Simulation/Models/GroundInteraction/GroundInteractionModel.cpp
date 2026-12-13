#include "GroundInteractionModel.h"

#include "../../../../Common/Clamp.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
// 地面效應容量及 FrameInput 的輪位索引
constexpr std::size_t kGroundEffectCapacity = 5;
constexpr std::size_t kNoseWheelIndex = 0;
constexpr std::size_t kLeftMainWheelIndex = 1;
constexpr std::size_t kRightMainWheelIndex = 2;

// 地面補充模型的速度（m/s）、重力（m/s²）及法向力門檻（N）
// 其他係數與比率無因次
constexpr double kMaximumSinkRate = 80.0;
constexpr double kGearSupportStart = 0.2;
constexpr double kGearSupportRange = 0.8;
constexpr double kGravity = 9.81;
constexpr double kNoseWheelLoadLimit = 0.45;
constexpr double kMainWheelLoadLimit = 1.15;
constexpr double kMinimumMainNormalForce = 1.0;
constexpr double kThrottleAverageFactor = 0.5;
constexpr double kRollingResistanceFactor = 0.035;
constexpr double kBrakeResistanceFactor = 0.85;
constexpr double kLowSpeedThreshold = 1.5;
constexpr double kIdleThrottleThreshold = 0.05;
constexpr double kStaticThrustResistanceFactor = 0.12;
constexpr double kMovingSpeedThreshold = 0.05;

// 機腹接觸距離（m）、彈簧剛度（N/m）、阻尼（N·s/m）及重量倍數上限
constexpr double kBellyContactBand = 0.03;
constexpr double kBellySpring = 260000.0;
constexpr double kBellyDamping = 40000.0;
constexpr double kBellyLoadLimit = 2.0;

// 滾動與煞車總阻力的機體軸作用點（m）
const Common::Vec3 kGroundResistancePoint(-0.9, -1.6, 0.0);

using Core::Simulation::GroundInteractionModelInput;
using Core::Simulation::GroundInteractionResult;

struct FallbackContext
{
	const Core::Simulation::GroundInteractionConfig& config;
	const GroundInteractionModelInput& input;
	double sink_rate = 0.0;
	double gear_support = 0.0;
};

struct FallbackGearLoads
{
	double total_force = 0.0;
	double left_main_normal = 0.0;
	double right_main_normal = 0.0;
	bool gear_contact = false;

	/// @brief 回傳兩個主輪的法向力總和（N）。
	double total_main_normal() const
	{
		return left_main_normal + right_main_normal;
	}
};

/// @brief 任一輪位缺少當幀懸吊回饋時回傳 true。
bool has_missing_suspension_feedback(const Core::FrameDataAvailability& availability)
{
	return std::any_of(availability.suspension.begin(),
	                   availability.suspension.end(),
	                   [](bool available)
	                   {
		                   return !available;
	                   });
}

/// @brief 任一輪位有當幀回饋且承重時回傳 true。
bool has_current_dcs_gear_contact(const GroundInteractionModelInput& input)
{
	for (std::size_t index = 0; index < Core::kFrameSuspensionWheelCount; ++index)
	{
		if (input.availability.suspension[index] && input.landing_gear.suspension[index].weight_on_wheel)
		{
			return true;
		}
	}
	return false;
}

/// @brief 由模型設定及輸入組合下沉速率與起落架支撐比例。
FallbackContext make_fallback_context(const Core::Simulation::GroundInteractionConfig& config,
                                      const GroundInteractionModelInput& input)
{
	return {
		config,
		input,
		Common::limit(-input.observation.velocity_world_mps.y, 0.0, kMaximumSinkRate),
		Common::limit((input.landing_gear.position_normalized - kGearSupportStart) / kGearSupportRange, 0.0, 1.0)
	};
}

/// @brief 依飛機俯仰、滾轉與機體軸位置回傳世界垂直位移（m）。
double world_vertical_offset(const Common::Vec3& point, const Core::AircraftState& observation)
{
	const double cos_pitch = std::cos(observation.pitch_rad);
	const double sin_pitch = std::sin(observation.pitch_rad);
	const double cos_roll = std::cos(observation.roll_rad);
	const double sin_roll = std::sin(observation.roll_rad);
	const double y_after_pitch = point.x * sin_pitch + point.y * cos_pitch;
	return y_after_pitch * cos_roll - point.z * sin_roll;
}

/// @brief 由指定輪位、壓縮量及下沉條件計算受限的輪上法向力（N）。
double wheel_force(const FallbackContext& context, std::size_t index, double compression)
{
	double force = compression * context.config.spring_rate_n_m[index] * context.gear_support;
	force += context.sink_rate * context.config.damping_n_s_m[index] * context.gear_support;
	const double weight = context.input.observation.mass_kg * kGravity;
	const double load_limit = index == kNoseWheelIndex ? kNoseWheelLoadLimit : kMainWheelLoadLimit;
	return Common::limit(force, 0.0, weight * load_limit);
}

/// @brief 保存輪位法向力並更新總力與接地狀態。
void record_wheel_load(std::size_t index, double force, FallbackGearLoads& loads)
{
	loads.total_force += force;
	loads.gear_contact = true;
	if (index == kLeftMainWheelIndex)
	{
		loads.left_main_normal = force;
	}
	if (index == kRightMainWheelIndex)
	{
		loads.right_main_normal = force;
	}
}

/// @brief 對缺少當幀回饋的輪位計算補充接觸力，回傳接地及負載資料。
FallbackGearLoads apply_wheel_contacts(const FallbackContext& context, GroundInteractionResult& result)
{
	FallbackGearLoads loads;
	// 保留有回饋輪位的接地判定
	loads.gear_contact = has_current_dcs_gear_contact(context.input);
	if (context.gear_support <= 0.0)
	{
		return loads;
	}

	// 計算缺少回饋輪位的接觸力
	for (std::size_t index = 0; index < Core::kFrameSuspensionWheelCount; ++index)
	{
		if (context.input.availability.suspension[index])
		{
			continue;
		}
		// 估算輪底離地高度與壓縮量
		const double wheel_bottom_agl =
		    context.input.observation.altitude_agl_m +
		    world_vertical_offset(context.config.gear_points_body_m[index], context.input.observation) -
		    context.input.landing_gear.wheel_radius_m[index];
		const double compression = context.config.contact_band_m[index] - wheel_bottom_agl;
		if (compression <= 0.0)
		{
			continue;
		}

		// 回報輪位支撐力並保存負載
		const double force = wheel_force(context, index, compression);
		result.effects.push_back(
		    Core::Simulation::make_local_force_effect({ 0.0, force, 0.0 }, context.config.gear_points_body_m[index]));
		record_wheel_load(index, force, loads);
	}
	return loads;
}

/// @brief 依左右主輪法向力與煞車指令回傳煞車加權法向力（N）。
double brake_normal_force(const GroundInteractionModelInput& input, const FallbackGearLoads& loads)
{
	return loads.left_main_normal * Common::limit(input.landing_gear.brake_left_normalized, 0.0, 1.0) +
	       loads.right_main_normal * Common::limit(input.landing_gear.brake_right_normalized, 0.0, 1.0);
}

/// @brief 依主輪負載、煞車、速度及推力產生縱向阻力效應。
void apply_longitudinal_resistance(const FallbackContext& context,
                                   const FallbackGearLoads& loads,
                                   GroundInteractionResult& result)
{
	// 驗證主輪有足夠法向力
	const double total_main_normal = loads.total_main_normal();
	if (total_main_normal <= kMinimumMainNormalForce)
	{
		return;
	}

	// 合成滾動、煞車與低速阻力
	const auto& input = context.input;
	const double forward_speed = input.observation.velocity_body_mps.x;
	const double speed_abs = std::fabs(forward_speed);
	const double speed_sign = forward_speed >= 0.0 ? 1.0 : -1.0;
	const double average_throttle = kThrottleAverageFactor * (input.engines.left.throttle_input_normalized +
	                                                          input.engines.right.throttle_input_normalized);
	const double brake_normal = brake_normal_force(input, loads);
	double resistance = total_main_normal * kRollingResistanceFactor + brake_normal * kBrakeResistanceFactor;
	if (speed_abs < kLowSpeedThreshold && average_throttle < kIdleThrottleThreshold)
	{
		resistance += Common::limit(input.total_thrust_force_n, 0.0, total_main_normal * kStaticThrustResistanceFactor);
	}

	// 依移動方向或靜止條件加入阻力
	if (speed_abs > kMovingSpeedThreshold)
	{
		result.effects.push_back(
		    Core::Simulation::make_local_force_effect({ -speed_sign * resistance, 0.0, 0.0 }, kGroundResistancePoint));
		return;
	}
	if (average_throttle < kIdleThrottleThreshold || brake_normal > kMinimumMainNormalForce)
	{
		result.effects.push_back(
		    Core::Simulation::make_local_force_effect({ -resistance, 0.0, 0.0 }, kGroundResistancePoint));
	}
}

/// @brief 起落架未接地且機腹進入接觸區間時，加入機腹支撐力。
void apply_belly_contact(const FallbackContext& context,
                         const FallbackGearLoads& loads,
                         GroundInteractionResult& result)
{
	// 確認起落架未接地
	if (loads.gear_contact)
	{
		return;
	}

	// 檢查機腹壓縮量
	const double belly_bottom_agl = context.input.observation.altitude_agl_m +
	                                world_vertical_offset(context.config.belly_point_body_m, context.input.observation);
	const double compression = kBellyContactBand - belly_bottom_agl;
	if (compression <= 0.0)
	{
		return;
	}

	// 計算並回報受限的機腹支撐力
	double force = compression * kBellySpring + context.sink_rate * kBellyDamping;
	force = Common::limit(force, 0.0, context.input.observation.mass_kg * kGravity * kBellyLoadLimit);
	result.effects.push_back(
	    Core::Simulation::make_local_force_effect({ 0.0, force, 0.0 }, context.config.belly_point_body_m));
}
}

namespace Core
{
namespace Simulation
{
struct GroundInteractionModel::Implementation
{
	/// @brief 驗證地面模型設定並配置效應容器。
	explicit Implementation(const GroundInteractionConfig& model_config)
	    : config(model_config)
	{
		validate_ground_interaction_config(config);
		result.effects.reserve(kGroundEffectCapacity);
	}

	/// @brief 按懸吊回饋可用性決定是否計算補充效應，回傳內部結果參考。
	const GroundInteractionResult& step(const GroundInteractionModelInput& input);

	const GroundInteractionConfig config;
	GroundInteractionResult result;
};

const GroundInteractionResult& GroundInteractionModel::Implementation::step(const GroundInteractionModelInput& input)
{
	// 判定是否啟用地面補充模型
	result.effects.clear();
	result.used_fallback = config.enable_fallback_ground_forces && has_missing_suspension_feedback(input.availability);
	if (!result.used_fallback)
	{
		return result;
	}

	// 計算輪位接觸、縱向阻力及機腹支撐
	const FallbackContext context = make_fallback_context(config, input);
	const FallbackGearLoads loads = apply_wheel_contacts(context, result);
	apply_longitudinal_resistance(context, loads, result);
	apply_belly_contact(context, loads, result);
	return result;
}

GroundInteractionModel::GroundInteractionModel(const GroundInteractionConfig& config)
    : implementation_(std::make_unique<Implementation>(config))
{
}

GroundInteractionModel::~GroundInteractionModel() = default;

const GroundInteractionResult& GroundInteractionModel::step(const GroundInteractionModelInput& input)
{
	return implementation_->step(input);
}
}
}
