#include "TestHarness.h"

#include "DcsBridge/Internal/DrawArgs.h"
#include "DcsBridge/Internal/ParamExport.h"
#include "Common/Units.h"

#include <array>

namespace
{
constexpr double kTolerance = 1e-9;
constexpr double kDrawArgTolerance = 1e-6;
constexpr std::size_t kDrawArgumentCount = DcsIds::DrawArgs::AirbrakeTertiary + 1;

using DrawArgumentBuffer = std::array<EdDrawArgument, kDrawArgumentCount>;

/// @brief 建立含可用旗標、舵面、起落架、引擎及燃油值的輸出測試樣本。
Core::FrameOutput make_frame_output()
{
	Core::FrameOutput output;
	output.availability.suspension = { true, false, false };
	output.availability.atmosphere = true;
	output.landing_gear.gear_position_normalized = 0.8;
	output.landing_gear.nose_wheel_steering_normalized = -0.25;
	output.landing_gear.brake_left_normalized = 0.35;
	output.landing_gear.brake_right_normalized = 0.45;
	output.landing_gear.wheel_spin_phase_0_1 = { 1.0, 2.0, 3.0 };
	output.controls = { 0.11,
		                0.12,
		                0.13,
		                0.2 * DcsBridge::kStabilatorVisualTravelRad,
		                -0.1 * DcsBridge::kFlaperonVisualTravelRad,
		                0.3 * DcsBridge::kRudderVisualTravelRad,
		                0.4,
		                0.5,
		                0.6 };
	output.engines[0] = { true, 0.7, 0.71, 0.72, 12000.0, 0.73, true, 0.74 };
	output.engines[1] = { false, 0.8, 0.81, 0.82, 13000.0, 0.83, false, 0.84 };
	output.flight.atmosphere_temperature_k = 288.0;
	output.suspension.any_weight_on_wheels = true;
	output.fuel = { 900.0, 200.0, 1100.0, 1.5 };
	return output;
}

/// @brief 核對飛行輸出轉為繪圖參數狀態時的欄位對應及舵面正規化。
void test_draw_arg_projection(Tests::Context& context)
{
	const DcsBridge::DrawArgState state = DcsBridge::make_draw_arg_state(make_frame_output());
	TEST_EXPECT_NEAR(context, state.gear_position_normalized, 0.8, kTolerance);
	TEST_EXPECT_NEAR(context, state.nose_wheel_steering_normalized, -0.25, kTolerance);
	TEST_EXPECT_NEAR(context, state.elevator_command_normalized, 0.2, kTolerance);
	TEST_EXPECT_NEAR(context, state.flaps_position_normalized, 0.4, kTolerance);
	TEST_EXPECT_NEAR(context, state.aileron_command_normalized, -0.1, kTolerance);
	TEST_EXPECT_NEAR(context, state.rudder_command_normalized, 0.3, kTolerance);
	TEST_EXPECT_NEAR(context, state.airbrake_position_normalized, 0.6, kTolerance);
	TEST_EXPECT_NEAR(context, state.left_afterburner_ratio_0_1, 0.73, kTolerance);
	TEST_EXPECT_NEAR(context, state.right_afterburner_ratio_0_1, 0.83, kTolerance);
	TEST_EXPECT_NEAR(context, state.left_nozzle_aperture_normalized, 0.74, kTolerance);
	TEST_EXPECT_NEAR(context, state.right_nozzle_aperture_normalized, 0.84, kTolerance);
	TEST_EXPECT_NEAR(context, state.slats_position_normalized, 0.5, kTolerance);
	TEST_EXPECT_NEAR(context, state.wheel_spin_phase_0_1[0], 1.0, kTolerance);
	TEST_EXPECT_NEAR(context, state.wheel_spin_phase_0_1[1], 2.0, kTolerance);
	TEST_EXPECT_NEAR(context, state.wheel_spin_phase_0_1[2], 3.0, kTolerance);
}

/// @brief 套用給定繪圖狀態，回傳填入後的繪圖參數緩衝區。
DrawArgumentBuffer apply_draw_args(const DcsBridge::DrawArgState& state)
{
	DrawArgumentBuffer draw_args = {};
	DcsBridge::set_draw_args(draw_args.data(), draw_args.size(), state);
	return draw_args;
}

/// @brief 核對指定索引的繪圖參數值。
void expect_draw_arg(Tests::Context& context, const DrawArgumentBuffer& draw_args, std::size_t index, double expected)
{
	TEST_EXPECT_NEAR(context, draw_args[index].f, expected, kDrawArgTolerance);
}

/// @brief 核對起落架位置寫入三個對應引數，前輪轉向寫入獨立引數。
void test_landing_gear_draw_args(Tests::Context& context)
{
	DcsBridge::DrawArgState state = {};
	state.gear_position_normalized = 0.75;
	state.nose_wheel_steering_normalized = -0.4;
	const DrawArgumentBuffer draw_args = apply_draw_args(state);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::NoseGear, 0.75);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::RightGear, 0.75);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::LeftGear, 0.75);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::NoseWheelSteering, -0.4);
}

/// @brief 比較指定方向舵命令的兩個繪圖引數與預期值。
void expect_rudder_pair(Tests::Context& context, double command, double expected)
{
	DcsBridge::DrawArgState state = {};
	state.rudder_command_normalized = command;
	const DrawArgumentBuffer draw_args = apply_draw_args(state);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::RudderPrimary, expected);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::RudderSecondary, expected);
}

/// @brief 確認兩個方向舵引數同步，且超出範圍的命令受限幅。
void test_rudder_draw_args(Tests::Context& context)
{
	expect_rudder_pair(context, -1.0, -1.0);
	expect_rudder_pair(context, 0.0, 0.0);
	expect_rudder_pair(context, 1.0, 1.0);
	expect_rudder_pair(context, -2.0, -1.0);
	expect_rudder_pair(context, 2.0, 1.0);
}

/// @brief 核對左右升降舵及副翼與襟翼合成後的引數。
void test_primary_control_surface_draw_args(Tests::Context& context)
{
	DcsBridge::DrawArgState state = {};
	state.elevator_command_normalized = 0.6;
	state.flaps_position_normalized = 0.4;
	state.aileron_command_normalized = -0.1;
	const DrawArgumentBuffer draw_args = apply_draw_args(state);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::LeftElevator, 0.6);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::RightElevator, 0.6);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::RightFlaperon, -0.5);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::LeftFlaperon, -0.3);
}

/// @brief 確認左右襟副翼對正、負副翼命令作相反變化。
void test_opposed_flaperon_directions(Tests::Context& context)
{
	DcsBridge::DrawArgState state = {};
	state.aileron_command_normalized = 1.0;
	DrawArgumentBuffer draw_args = apply_draw_args(state);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::RightFlaperon, 1.0);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::LeftFlaperon, -1.0);
	state.aileron_command_normalized = -1.0;
	draw_args = apply_draw_args(state);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::RightFlaperon, -1.0);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::LeftFlaperon, 1.0);
}

/// @brief 核對各片減速板及前緣襟翼的繪圖引數。
void test_secondary_surface_draw_args(Tests::Context& context)
{
	DcsBridge::DrawArgState state = {};
	state.airbrake_position_normalized = 0.7;
	state.slats_position_normalized = 0.8;
	const DrawArgumentBuffer draw_args = apply_draw_args(state);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::AirbrakePrimary, 0.7);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::AirbrakeSecondary, 0.7);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::AirbrakeTertiary, 0.7);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::LeftSlat, 0.8);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::RightSlat, 0.8);
}

/// @brief 核對左右後燃器比例與噴嘴開度寫入各自的引數。
void test_engine_draw_args(Tests::Context& context)
{
	DcsBridge::DrawArgState state = {};
	state.left_afterburner_ratio_0_1 = 0.25;
	state.right_afterburner_ratio_0_1 = 0.75;
	state.left_nozzle_aperture_normalized = 0.2;
	state.right_nozzle_aperture_normalized = 0.9;
	const DrawArgumentBuffer draw_args = apply_draw_args(state);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::LeftAfterburner, 0.25);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::RightAfterburner, 0.75);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::LeftNozzle, 0.2);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::RightNozzle, 0.9);
}

/// @brief 核對三個輪位的旋轉相位寫入各自的引數。
void test_wheel_spin_draw_args(Tests::Context& context)
{
	DcsBridge::DrawArgState state = {};
	state.wheel_spin_phase_0_1[0] = 0.1;
	state.wheel_spin_phase_0_1[1] = 0.2;
	state.wheel_spin_phase_0_1[2] = 0.3;
	const DrawArgumentBuffer draw_args = apply_draw_args(state);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::NoseWheelSpin, 0.1);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::LeftWheelSpin, 0.2);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::RightWheelSpin, 0.3);
}

/// @brief 以越界輸入核對繪圖欄位各自使用的單向或雙向範圍。
void test_draw_arg_clamping(Tests::Context& context)
{
	DcsBridge::DrawArgState state = {};
	state.gear_position_normalized = 2.0;
	state.nose_wheel_steering_normalized = -2.0;
	state.elevator_command_normalized = 2.0;
	state.flaps_position_normalized = 2.0;
	state.aileron_command_normalized = 2.0;
	state.rudder_command_normalized = 2.0;
	state.airbrake_position_normalized = 2.0;
	state.left_afterburner_ratio_0_1 = -2.0;
	state.right_afterburner_ratio_0_1 = 2.0;
	state.left_nozzle_aperture_normalized = 2.0;
	state.right_nozzle_aperture_normalized = -2.0;
	state.slats_position_normalized = 2.0;

	// 核對操縱面與起落架的限幅端點
	const DrawArgumentBuffer draw_args = apply_draw_args(state);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::NoseGear, 1.0);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::NoseWheelSteering, -1.0);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::LeftElevator, 1.0);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::RightFlaperon, 1.0);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::LeftFlaperon, -1.0);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::RudderPrimary, 1.0);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::AirbrakePrimary, 1.0);

	// 核對後燃器與噴嘴限制在零到一
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::LeftAfterburner, 0.0);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::RightAfterburner, 1.0);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::LeftNozzle, 1.0);
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::RightNozzle, 0.0);

	// 核對前緣襟翼的開度上限
	expect_draw_arg(context, draw_args, DcsIds::DrawArgs::LeftSlat, 1.0);
}

/// @brief 核對飛行輸出轉為參數匯出狀態的可用性、操縱、引擎及燃油欄位。
void test_param_projection(Tests::Context& context)
{
	const DcsBridge::ParamExportState state = DcsBridge::make_param_export_state(make_frame_output());

	// 核對資料可用性與起落架輸出
	TEST_EXPECT(context, state.suspension_feedback_available);
	TEST_EXPECT(context, state.atmosphere_available);
	TEST_EXPECT(context, state.any_weight_on_wheels);
	TEST_EXPECT_NEAR(context, state.gear_position_normalized, 0.8, kTolerance);
	TEST_EXPECT_NEAR(context, state.nose_wheel_steering_normalized, -0.25, kTolerance);
	TEST_EXPECT_NEAR(context, state.wheel_spin_phase_0_1[2], 3.0, kTolerance);
	TEST_EXPECT_NEAR(context, state.wheel_brake_left_normalized, 0.35, kTolerance);
	TEST_EXPECT_NEAR(context, state.wheel_brake_right_normalized, 0.45, kTolerance);

	// 核對三軸操縱輸入
	TEST_EXPECT_NEAR(context, state.pitch_input_normalized, 0.11, kTolerance);
	TEST_EXPECT_NEAR(context, state.roll_input_normalized, 0.12, kTolerance);
	TEST_EXPECT_NEAR(context, state.yaw_input_normalized, 0.13, kTolerance);

	// 核對雙發動機狀態與油門訊號
	TEST_EXPECT(context, state.left_engine_switch);
	TEST_EXPECT(context, !state.right_engine_switch);
	TEST_EXPECT_NEAR(context, state.left_throttle_input_normalized, 0.7, kTolerance);
	TEST_EXPECT_NEAR(context, state.right_throttle_input_normalized, 0.8, kTolerance);
	TEST_EXPECT_NEAR(context, state.left_throttle_output_normalized, 0.71, kTolerance);
	TEST_EXPECT_NEAR(context, state.right_throttle_output_normalized, 0.81, kTolerance);
	TEST_EXPECT_NEAR(context, state.left_engine_power_readout_normalized, 0.72, kTolerance);
	TEST_EXPECT_NEAR(context, state.right_engine_power_readout_normalized, 0.82, kTolerance);
	TEST_EXPECT_NEAR(context, state.left_thrust_force_n, 12000.0, kTolerance);
	TEST_EXPECT_NEAR(context, state.right_thrust_force_n, 13000.0, kTolerance);

	// 核對大氣與燃油讀值
	TEST_EXPECT_NEAR(context, state.atmosphere_temperature_k, 288.0, kTolerance);
	TEST_EXPECT_NEAR(context, state.internal_fuel_kg, 900.0, kTolerance);
	TEST_EXPECT_NEAR(context, state.total_fuel_kg, 1100.0, kTolerance);
	TEST_EXPECT_NEAR(context, state.total_fuel_flow_kg_s, 1.5, kTolerance);
}

/// @brief 確認空白飛行輸出未將懸吊或大氣資料標成可用。
void test_unavailable_projection_metadata(Tests::Context& context)
{
	const DcsBridge::ParamExportState state = DcsBridge::make_param_export_state(Core::FrameOutput());
	TEST_EXPECT(context, !state.suspension_feedback_available);
	TEST_EXPECT(context, !state.atmosphere_available);
}
}

void run_output_adapter_tests(Tests::Context& context)
{
	test_draw_arg_projection(context);
	test_landing_gear_draw_args(context);
	test_rudder_draw_args(context);
	test_primary_control_surface_draw_args(context);
	test_opposed_flaperon_directions(context);
	test_secondary_surface_draw_args(context);
	test_engine_draw_args(context);
	test_wheel_spin_draw_args(context);
	test_draw_arg_clamping(context);
	test_param_projection(context);
	test_unavailable_projection_metadata(context);
}
