#pragma once

#include "../../Common/Clamp.h"
#include "../../Common/Units.h"
#include "../../Core/Contracts/FrameContracts.h"
#include "../../DcsIds/DrawArgs.h"
#include "../../include/FM/wHumanCustomPhysicsAPI.h"
#include <stddef.h>

namespace DcsBridge
{
inline constexpr double kStabilatorVisualTravelRad = Common::rad(25.0);
inline constexpr double kFlaperonVisualTravelRad = Common::rad(22.0);
inline constexpr double kRudderVisualTravelRad = Common::rad(30.0);

/// @brief 從核心畫面輸出換算後的模型動畫狀態。
struct DrawArgState
{
	double gear_position_normalized;
	double nose_wheel_steering_normalized;
	double elevator_command_normalized;
	double flaps_position_normalized;
	double aileron_command_normalized;
	double rudder_command_normalized;
	double airbrake_position_normalized;
	double left_afterburner_ratio_0_1;
	double right_afterburner_ratio_0_1;
	double right_nozzle_aperture_normalized;
	double left_nozzle_aperture_normalized;
	double slats_position_normalized;
	double wheel_spin_phase_0_1[3];
};

/// @brief 將核心輸出的舵面角度與動作狀態轉成模型動畫值。
inline DrawArgState make_draw_arg_state(const Core::FrameOutput& output)
{
	return { output.landing_gear.gear_position_normalized,
		     output.landing_gear.nose_wheel_steering_normalized,
		     output.controls.symmetric_stabilator_position_rad / kStabilatorVisualTravelRad,
		     output.controls.flaps_position_normalized,
		     output.controls.differential_flaperon_position_rad / kFlaperonVisualTravelRad,
		     output.controls.rudder_position_rad / kRudderVisualTravelRad,
		     output.controls.airbrake_position_normalized,
		     output.engines[0].afterburner_ratio_0_1,
		     output.engines[1].afterburner_ratio_0_1,
		     output.engines[1].nozzle_aperture_normalized,
		     output.engines[0].nozzle_aperture_normalized,
		     output.controls.slats_position_normalized,
		     { output.landing_gear.wheel_spin_phase_0_1[0],
		       output.landing_gear.wheel_spin_phase_0_1[1],
		       output.landing_gear.wheel_spin_phase_0_1[2] } };
}

/// @brief 將起落架位置與前輪轉向寫入動畫引數陣列。
inline void set_gear_draw_args(EdDrawArgument* drawargs, const DrawArgState& state)
{
	drawargs[DcsIds::DrawArgs::NoseGear].f = (float)Common::limit(state.gear_position_normalized, 0, 1);
	drawargs[DcsIds::DrawArgs::RightGear].f = (float)Common::limit(state.gear_position_normalized, 0, 1);
	drawargs[DcsIds::DrawArgs::LeftGear].f = (float)Common::limit(state.gear_position_normalized, 0, 1);
	drawargs[DcsIds::DrawArgs::NoseWheelSteering].f = (float)Common::limit(state.nose_wheel_steering_normalized, -1, 1);
}

/// @brief 將對稱平尾位置寫入左右升降舵的動畫引數。
inline void set_elevator_draw_args(EdDrawArgument* drawargs, const DrawArgState& state)
{
	drawargs[DcsIds::DrawArgs::LeftElevator].f = (float)Common::limit(state.elevator_command_normalized, -1, 1);
	drawargs[DcsIds::DrawArgs::RightElevator].f = (float)Common::limit(state.elevator_command_normalized, -1, 1);
}

/// @brief 合成襟翼位置與差動副翼位置，寫入兩側襟副翼的動畫引數。
inline void set_flaperon_draw_args(EdDrawArgument* drawargs, const DrawArgState& state)
{
	// 模型以負值表示襟翼後緣下偏，在動畫映射時反轉襟翼正值
	const double flap_visual = -Common::limit(state.flaps_position_normalized, 0.0, 1.0);
	drawargs[DcsIds::DrawArgs::RightFlaperon].f =
	    (float)Common::limit(flap_visual + state.aileron_command_normalized, -1, 1);
	drawargs[DcsIds::DrawArgs::LeftFlaperon].f =
	    (float)Common::limit(flap_visual - state.aileron_command_normalized, -1, 1);
}

/// @brief 將方向舵位置寫入兩個方向舵動畫引數。
inline void set_rudder_draw_args(EdDrawArgument* drawargs, const DrawArgState& state)
{
	drawargs[DcsIds::DrawArgs::RudderPrimary].f = (float)Common::limit(state.rudder_command_normalized, -1, 1);
	drawargs[DcsIds::DrawArgs::RudderSecondary].f = (float)Common::limit(state.rudder_command_normalized, -1, 1);
}

/// @brief 將減速板位置寫入對應的三個動畫引數。
inline void set_airbrake_draw_args(EdDrawArgument* drawargs, const DrawArgState& state)
{
	drawargs[DcsIds::DrawArgs::AirbrakePrimary].f = (float)Common::limit(state.airbrake_position_normalized, 0, 1);
	drawargs[DcsIds::DrawArgs::AirbrakeSecondary].f = (float)Common::limit(state.airbrake_position_normalized, 0, 1);
	drawargs[DcsIds::DrawArgs::AirbrakeTertiary].f = (float)Common::limit(state.airbrake_position_normalized, 0, 1);
}

/// @brief 將左右發動機的後燃器比例與噴嘴開度寫入模型。
inline void set_engine_draw_args(EdDrawArgument* drawargs, const DrawArgState& state)
{
	// 套用左右後燃器比例
	drawargs[DcsIds::DrawArgs::LeftAfterburner].f = (float)Common::limit(state.left_afterburner_ratio_0_1, 0, 1);
	drawargs[DcsIds::DrawArgs::RightAfterburner].f = (float)Common::limit(state.right_afterburner_ratio_0_1, 0, 1);

	// 套用右、左發動機的噴嘴開度，模型引數分別為 89、90
	drawargs[DcsIds::DrawArgs::RightNozzle].f = (float)Common::limit(state.right_nozzle_aperture_normalized, 0, 1);
	drawargs[DcsIds::DrawArgs::LeftNozzle].f = (float)Common::limit(state.left_nozzle_aperture_normalized, 0, 1);
}

/// @brief 將前緣翼面位置寫入左右動畫引數。
inline void set_slat_draw_args(EdDrawArgument* drawargs, const DrawArgState& state)
{
	// 引數 9、10 控制前緣翼面，引數 11、12 控制襟副翼
	const double slat_visual = Common::limit(state.slats_position_normalized, 0.0, 1.0);
	drawargs[DcsIds::DrawArgs::LeftSlat].f = (float)slat_visual;
	drawargs[DcsIds::DrawArgs::RightSlat].f = (float)slat_visual;
}

/// @brief 將三個輪位的輪轉相位寫入各自的動畫引數。
inline void set_wheel_draw_args(EdDrawArgument* drawargs, const DrawArgState& state)
{
	drawargs[DcsIds::DrawArgs::NoseWheelSpin].f = (float)state.wheel_spin_phase_0_1[0];
	drawargs[DcsIds::DrawArgs::LeftWheelSpin].f = (float)state.wheel_spin_phase_0_1[1];
	drawargs[DcsIds::DrawArgs::RightWheelSpin].f = (float)state.wheel_spin_phase_0_1[2];
}

/// @brief 將狀態寫入已由呼叫端驗證容量的模型動畫引數陣列。
inline void set_draw_args(EdDrawArgument* drawargs, size_t size, const DrawArgState& state)
{
	(void)size;
	// 更新起落架與操縱面動畫
	set_gear_draw_args(drawargs, state);
	set_elevator_draw_args(drawargs, state);
	set_flaperon_draw_args(drawargs, state);
	set_rudder_draw_args(drawargs, state);
	set_airbrake_draw_args(drawargs, state);

	// 更新發動機、前緣翼面與輪轉動畫
	set_engine_draw_args(drawargs, state);
	set_slat_draw_args(drawargs, state);
	set_wheel_draw_args(drawargs, state);
}
}
