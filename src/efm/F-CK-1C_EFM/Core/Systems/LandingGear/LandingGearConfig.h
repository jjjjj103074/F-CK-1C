#pragma once

#include "../../Contracts/FrameContracts.h"

#include <array>

namespace Core
{
namespace Systems
{
struct LandingGearConfig
{
	std::array<double, kFrameSuspensionWheelCount> wheel_radius_m = {};
};

/// @brief 驗證設定中的各輪半徑均為有限正值。
void validate_landing_gear_config(const LandingGearConfig& config);
/// @brief 回傳各輪的預設輪胎半徑設定。
const LandingGearConfig& fck1c_landing_gear_config();
}
}
