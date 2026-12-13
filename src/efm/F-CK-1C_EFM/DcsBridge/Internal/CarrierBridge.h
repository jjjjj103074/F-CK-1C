#pragma once

#include "../../include/FM/wHumanCustomPhysicsAPI.h"

#include <mutex>

namespace DcsBridge
{
namespace Internal
{
struct CarrierBridgeConfig
{
	double reference_thrust_n = 0.0;
};

struct CarrierLaunchInput
{
	double left_throttle_output_normalized = 0.0;
};

/// @brief 保存 DCS 彈射事件的階段，並在符合條件時送出彈射準備事件。
class CarrierBridge final
{
public:
	/// @brief 由模擬設定擷取彈射事件使用的參考推力。
	explicit CarrierBridge(const CarrierBridgeConfig& config);

	CarrierBridge(const CarrierBridge&) = delete;
	CarrierBridge& operator=(const CarrierBridge&) = delete;

	/// @brief 將彈射階段重設為閒置。
	void reset();
	/// @brief 依彈射階段和左發動機油門輸出決定是否填入模擬彈射事件。回傳本次是否填入事件。
	bool pop_event(const CarrierLaunchInput& input, ed_fm_simulation_event& output);
	/// @brief 依 DCS 彈射事件的階段更新本機狀態。此接口固定回傳 false。
	bool push_event(const ed_fm_simulation_event& input);

private:
	enum class LaunchPhase
	{
		Idle,
		Armed,
		Issued,
		Started
	};

	const double reference_thrust_n_;
	std::mutex mutex_;
	LaunchPhase phase_ = LaunchPhase::Idle;
};
}
}
