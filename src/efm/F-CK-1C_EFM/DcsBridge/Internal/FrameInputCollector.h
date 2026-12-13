#pragma once

#include "../../Core/Contracts/FrameContracts.h"

#include <mutex>

namespace DcsBridge
{
namespace Internal
{
/// @brief 彙整各 DCS 回呼收到的輸入，供模擬畫面取得一致的資料快照。
class FrameInputCollector final
{
public:
	FrameInputCollector() = default;
	FrameInputCollector(const FrameInputCollector&) = delete;
	FrameInputCollector& operator=(const FrameInputCollector&) = delete;

	/// @brief 以預設值重建輸入及可用標記。
	void reset();
	/// @brief 保存大氣回呼樣本並標記大氣資料可用。
	void publish_atmosphere(const Core::AtmosphereInput& sample);
	/// @brief 保存地表回呼樣本並標記地表資料可用。
	void publish_surface(const Core::SurfaceInput& sample);
	/// @brief 保存質量狀態樣本並標記質量資料可用。
	void publish_mass(const Core::MassStateInput& sample);
	/// @brief 保存世界座標運動樣本並標記該資料可用。
	void publish_world_kinematics(const Core::WorldKinematicsInput& sample);
	/// @brief 保存機體座標運動樣本並標記該資料可用。
	void publish_body_kinematics(const Core::BodyKinematicsInput& sample);
	/// @brief 依樣本輪位保存懸吊回饋並標記可用；輪位超出範圍時回傳 false。
	bool publish_suspension(const Core::SuspensionFeedbackInput& sample);
	/// @brief 保存座艙觀測樣本。
	void publish_cockpit_observation(const Core::CockpitObservation& sample);
	/// @brief 以秒數 dt_s 組成回傳快照，並在相同鎖定內清除收集器各輪的懸吊可用標記。
	Core::FrameInput snapshot(double dt_s);

private:
	std::mutex mutex_;
	Core::FrameInput latest_;
};
}
}
