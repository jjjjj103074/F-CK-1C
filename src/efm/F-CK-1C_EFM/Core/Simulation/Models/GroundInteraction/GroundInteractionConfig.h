#pragma once

#include "../../../../Common/Vec3.h"
#include "../../../Contracts/FrameContracts.h"

#include <array>

namespace Core
{
namespace Simulation
{
struct GroundInteractionConfig
{
	std::array<Common::Vec3, kFrameSuspensionWheelCount> gear_points_body_m = {};
	std::array<double, kFrameSuspensionWheelCount> spring_rate_n_m = {};
	std::array<double, kFrameSuspensionWheelCount> damping_n_s_m = {};
	std::array<double, kFrameSuspensionWheelCount> contact_band_m = {};
	Common::Vec3 belly_point_body_m;
	bool enable_fallback_ground_forces = false;
};

/// @brief 驗證接觸位置、輪位剛度、阻尼與接觸範圍，配置無效時拋出 std::invalid_argument。
void validate_ground_interaction_config(const GroundInteractionConfig& config);
/// @brief 回傳此模擬模型的 F-CK-1C 固定設定。
const GroundInteractionConfig& fck1c_ground_interaction_config();
}
}
