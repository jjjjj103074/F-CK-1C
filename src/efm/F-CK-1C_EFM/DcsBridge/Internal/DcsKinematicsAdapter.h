#pragma once

#include "Core/Contracts/FrameContracts.h"
#include "Common/Vec3.h"

namespace DcsBridge
{
namespace Internal
{
/// @brief 將 DCS 機體座標的角加速度與角速度分量，依核心的滾轉、俯仰、偏航欄位順序回傳。
inline Core::BodyAngularKinematicsInput adapt_dcs_body_angular_kinematics(
    const Common::Vec3& angular_acceleration_dcs_rad_s2,
    const Common::Vec3& angular_velocity_dcs_rad_s)
{
	// 保留 DCS 機體座標正號：+x 右滾、+z 抬頭、+y 左偏航
	return { angular_acceleration_dcs_rad_s2.x, angular_acceleration_dcs_rad_s2.z, angular_acceleration_dcs_rad_s2.y,
		     angular_velocity_dcs_rad_s.x,      angular_velocity_dcs_rad_s.z,      angular_velocity_dcs_rad_s.y };
}
}
}
