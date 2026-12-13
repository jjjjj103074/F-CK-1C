#pragma once

#include "Common/Clamp.h"

#include <cmath>
#include <stdexcept>

namespace Systems
{
/// @brief 單一操縱軸的輸入、鍵盤方向、輸入模式及配平。
struct PrimaryAxisState
{
	double input = 0.0;
	int discrete = 0;
	bool analog = true;
	double trim = 0.0;
};

struct PrimaryControlState
{
	PrimaryAxisState pitch;
	PrimaryAxisState roll;
	PrimaryAxisState yaw;
};

/// @brief 單側油門的軸與鍵盤命令、作用來源和輸出。
struct ThrottleChannelState
{
	double axis_cmd = 0.0;
	double keyboard_cmd = 0.0;
	bool use_axis = false;
	double pilot_cmd = 0.0;
};

struct ThrottleInputState
{
	bool axis_inverted = true;
	ThrottleChannelState left;
	ThrottleChannelState right;
};

/// @brief 用給定初值重設單側油門各輸入與輸出，切換至鍵盤來源。
inline void reset_throttle_channel(ThrottleChannelState& channel, double command)
{
	channel.axis_cmd = command;
	channel.keyboard_cmd = command;
	channel.use_axis = false;
	channel.pilot_cmd = command;
}

/// @brief 以各自指定的初值重設左右油門通道。
inline void reset_throttle_inputs(ThrottleInputState& throttles, double left_command, double right_command)
{
	reset_throttle_channel(throttles.left, left_command);
	reset_throttle_channel(throttles.right, right_command);
}

/// @brief 設定 [−1, 1] 內的類比操縱值並清除離散方向。
inline void set_primary_axis_input(PrimaryAxisState& axis, double value)
{
	axis.input = Common::limit(value, -1.0, 1.0);
	axis.analog = true;
	axis.discrete = 0;
}

/// @brief 記錄離散操縱方向並切換到鍵盤模式。
inline void set_primary_discrete_input(PrimaryAxisState& axis, int discrete)
{
	axis.discrete = discrete;
	axis.analog = false;
}

/// @brief 將相對調整量加到指定操縱軸的配平。
inline void adjust_primary_trim(PrimaryAxisState& axis, double delta)
{
	axis.trim += delta;
}

/// @brief 將指定操縱軸的配平恢復至零。
inline void reset_primary_trim(PrimaryAxisState& axis)
{
	axis.trim = 0.0;
}

/// @brief 以正規化輸入設定俯仰類比軸。
inline void set_pitch_axis_input(PrimaryControlState& controls, double value)
{
	set_primary_axis_input(controls.pitch, value);
}

/// @brief 以正規化輸入設定滾轉類比軸。
inline void set_roll_axis_input(PrimaryControlState& controls, double value)
{
	set_primary_axis_input(controls.roll, value);
}

/// @brief 以正規化輸入設定偏航類比軸。
inline void set_yaw_axis_input(PrimaryControlState& controls, double value)
{
	set_primary_axis_input(controls.yaw, value);
}

/// @brief 設定俯仰鍵盤操縱方向。
inline void set_pitch_discrete_input(PrimaryControlState& controls, int discrete)
{
	set_primary_discrete_input(controls.pitch, discrete);
}

/// @brief 設定滾轉鍵盤操縱方向。
inline void set_roll_discrete_input(PrimaryControlState& controls, int discrete)
{
	set_primary_discrete_input(controls.roll, discrete);
}

/// @brief 設定偏航鍵盤操縱方向。
inline void set_yaw_discrete_input(PrimaryControlState& controls, int discrete)
{
	set_primary_discrete_input(controls.yaw, discrete);
}

/// @brief 依相對調整量修改俯仰配平。
inline void adjust_pitch_trim(PrimaryControlState& controls, double delta)
{
	adjust_primary_trim(controls.pitch, delta);
}

/// @brief 依相對調整量修改滾轉配平。
inline void adjust_roll_trim(PrimaryControlState& controls, double delta)
{
	adjust_primary_trim(controls.roll, delta);
}

/// @brief 依相對調整量修改偏航配平。
inline void adjust_yaw_trim(PrimaryControlState& controls, double delta)
{
	adjust_primary_trim(controls.yaw, delta);
}

/// @brief 將俯仰、滾轉與偏航配平歸零。
inline void reset_primary_trims(PrimaryControlState& controls)
{
	reset_primary_trim(controls.pitch);
	reset_primary_trim(controls.roll);
	reset_primary_trim(controls.yaw);
}

/// @brief 將三軸的操縱輸入與配平歸零。
inline void reset_primary_commands(PrimaryControlState& controls)
{
	controls.pitch.input = 0.0;
	controls.pitch.trim = 0.0;
	controls.roll.input = 0.0;
	controls.roll.trim = 0.0;
	controls.yaw.input = 0.0;
	controls.yaw.trim = 0.0;
}

struct PrimaryAxisDynamics
{
	double command_rate_normalized_s = 0.0;
	double centering_retention_per_reference_tick = 1.0;
	double centering_positive_threshold = 0.0;
	double centering_negative_threshold = 0.0;
	bool center_only_outside_thresholds = false;
};

/// @brief 依鍵盤方向與回中閾值判定該軸是否需回中。
inline bool should_center_axis(const PrimaryAxisState& axis, const PrimaryAxisDynamics& dynamics)
{
	return axis.discrete == 0 &&
	       (!dynamics.center_only_outside_thresholds || axis.input > dynamics.centering_positive_threshold ||
	        axis.input < dynamics.centering_negative_threshold);
}

/// @brief 以步長與回中設定處理類比或鍵盤狀態，回傳單軸更新結果。
inline PrimaryAxisState update_primary_axis(const PrimaryAxisState& current,
                                            const PrimaryAxisDynamics& dynamics,
                                            double dt_s)
{
	constexpr double kReferenceUpdateRateHz = 64.0;
	constexpr double kDiscreteCommandThreshold = 0.1;
	// 驗證操縱模型的步長
	if (!std::isfinite(dt_s) || dt_s <= 0.0)
	{
		throw std::invalid_argument("PilotControls axis dt must be positive and finite.");
	}

	// 保留有效的類比輸入
	PrimaryAxisState next = current;
	if (current.analog)
	{
		next.input = Common::limit(current.input, -1.0, 1.0);
		return next;
	}

	// 依按鍵方向與步長累積操縱量
	if (std::fabs(static_cast<double>(current.discrete)) > kDiscreteCommandThreshold)
	{
		next.input =
		    Common::limit(current.input + current.discrete * dynamics.command_rate_normalized_s * dt_s, -1.0, 1.0);
		return next;
	}

	// 依經過的時間讓無按鍵輸入回中
	if (should_center_axis(current, dynamics))
	{
		next.input *= std::pow(dynamics.centering_retention_per_reference_tick, dt_s * kReferenceUpdateRateHz);
	}
	return next;
}

/// @brief 依有效步長推進三軸，限制配平並回傳新狀態。
inline PrimaryControlState update_primary_control_inputs(const PrimaryControlState& current, double dt_s);

/// @brief 將俯仰或滾轉配平限制在容許範圍內。
inline double clamp_pitch_roll_trim(double trim)
{
	return Common::limit(trim, -0.3, 0.3);
}

/// @brief 將偏航配平限制在容許範圍內。
inline double clamp_yaw_trim(double trim)
{
	return Common::limit(trim, -0.2, 0.2);
}

inline PrimaryControlState update_primary_control_inputs(const PrimaryControlState& current, double dt_s)
{
	// 按各軸設定鍵盤變化率與參考步進的回中保留比例
	constexpr double kPitchYawCommandRateNormalizedS = 0.224;
	constexpr double kRollCommandRateNormalizedS = 0.256;
	constexpr double kPitchCenteringRetention = 0.98;
	constexpr double kRollYawCenteringRetention = 0.9;
	constexpr double kPitchPositiveCenteringThreshold = 0.7;
	constexpr double kPitchNegativeCenteringThreshold = -0.5;
	constexpr PrimaryAxisDynamics kPitchDynamics = { kPitchYawCommandRateNormalizedS,
		                                             kPitchCenteringRetention,
		                                             kPitchPositiveCenteringThreshold,
		                                             kPitchNegativeCenteringThreshold,
		                                             true };
	constexpr PrimaryAxisDynamics kRollDynamics = { kRollCommandRateNormalizedS,
		                                            kRollYawCenteringRetention,
		                                            0.0,
		                                            0.0,
		                                            false };
	constexpr PrimaryAxisDynamics kYawDynamics = { kPitchYawCommandRateNormalizedS,
		                                           kRollYawCenteringRetention,
		                                           0.0,
		                                           0.0,
		                                           false };

	// 推進各軸的操縱量
	PrimaryControlState next = current;
	next.pitch = update_primary_axis(current.pitch, kPitchDynamics, dt_s);
	next.roll = update_primary_axis(current.roll, kRollDynamics, dt_s);
	next.yaw = update_primary_axis(current.yaw, kYawDynamics, dt_s);

	// 限制各軸配平範圍
	next.pitch.trim = clamp_pitch_roll_trim(next.pitch.trim);
	next.roll.trim = clamp_pitch_roll_trim(next.roll.trim);
	next.yaw.trim = clamp_yaw_trim(next.yaw.trim);
	return next;
}

/// @brief 將裝置原始軸值轉為 [0, 1] 的油門量，依設定反向。
inline double normalize_throttle_axis(double raw_value, bool throttle_axis_inverted)
{
	double normalized = Common::limit((raw_value + 1.0) * 0.5, 0.0, 1.0);
	if (throttle_axis_inverted)
	{
		normalized = 1.0 - normalized;
	}
	return Common::limit(normalized, 0.0, 1.0);
}

/// @brief 檢查軸值的變動幅度是否超過給定門檻。
inline bool throttle_axis_changed(double new_value, double old_value, double epsilon)
{
	const double delta = (new_value > old_value) ? (new_value - old_value) : (old_value - new_value);
	return delta > epsilon;
}

/// @brief 儲存正規化軸值，變動超過門檻時切換至軸輸入。
inline void set_throttle_axis_channel(ThrottleChannelState& channel, double normalized_value)
{
	if (throttle_axis_changed(normalized_value, channel.axis_cmd, 1e-4))
	{
		channel.use_axis = true;
	}
	channel.axis_cmd = normalized_value;
}

/// @brief 將裝置軸輸入同時套用至左右油門。
inline void set_common_throttle_axis(ThrottleInputState& throttles, double raw_value)
{
	const double normalized = normalize_throttle_axis(raw_value, throttles.axis_inverted);
	set_throttle_axis_channel(throttles.left, normalized);
	set_throttle_axis_channel(throttles.right, normalized);
}

/// @brief 將裝置軸輸入套用至左油門。
inline void set_left_throttle_axis(ThrottleInputState& throttles, double raw_value)
{
	const double normalized = normalize_throttle_axis(raw_value, throttles.axis_inverted);
	set_throttle_axis_channel(throttles.left, normalized);
}

/// @brief 將裝置軸輸入套用至右油門。
inline void set_right_throttle_axis(ThrottleInputState& throttles, double raw_value)
{
	const double normalized = normalize_throttle_axis(raw_value, throttles.axis_inverted);
	set_throttle_axis_channel(throttles.right, normalized);
}

/// @brief 按作用中的輸入來源選出並限制油門命令。
inline double resolve_pilot_throttle_cmd(double axis_cmd, double keyboard_cmd, bool use_axis)
{
	return Common::limit(use_axis ? axis_cmd : keyboard_cmd, 0.0, 1.0);
}

/// @brief 以作用中的油門命令作為鍵盤增減的基準。
inline double resolve_keyboard_throttle_base(double axis_cmd, double keyboard_cmd, bool use_axis)
{
	return Common::limit(use_axis ? axis_cmd : keyboard_cmd, 0.0, 1.0);
}

/// @brief 依相對增量調整指定油門並切換至鍵盤來源。
inline void step_keyboard_throttle_channel(ThrottleChannelState& channel, double delta)
{
	channel.keyboard_cmd =
	    Common::limit(resolve_keyboard_throttle_base(channel.axis_cmd, channel.keyboard_cmd, channel.use_axis) + delta,
	                  0.0,
	                  1.0);
	channel.use_axis = false;
}

/// @brief 將相同的鍵盤相對增量套用至左右油門。
inline void step_common_keyboard_throttle(ThrottleInputState& throttles, double delta)
{
	step_keyboard_throttle_channel(throttles.left, delta);
	step_keyboard_throttle_channel(throttles.right, delta);
}

/// @brief 將鍵盤相對增量套用至左油門。
inline void step_left_keyboard_throttle(ThrottleInputState& throttles, double delta)
{
	step_keyboard_throttle_channel(throttles.left, delta);
}

/// @brief 將鍵盤相對增量套用至右油門。
inline void step_right_keyboard_throttle(ThrottleInputState& throttles, double delta)
{
	step_keyboard_throttle_channel(throttles.right, delta);
}

/// @brief 依各側選定的輸入來源更新左右油門命令。
inline void update_pilot_throttle_cmds(ThrottleInputState& throttles)
{
	throttles.left.pilot_cmd =
	    resolve_pilot_throttle_cmd(throttles.left.axis_cmd, throttles.left.keyboard_cmd, throttles.left.use_axis);
	throttles.right.pilot_cmd =
	    resolve_pilot_throttle_cmd(throttles.right.axis_cmd, throttles.right.keyboard_cmd, throttles.right.use_axis);
}

}
