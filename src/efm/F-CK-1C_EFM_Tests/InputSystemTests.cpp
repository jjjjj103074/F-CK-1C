#include "TestHarness.h"

#include "Core/Systems/PilotControls/InputModel.h"

namespace
{
constexpr double kTolerance = 1e-9;
constexpr double kReferenceAxisDt = 1.0 / 64.0;
constexpr double kHalfReferenceAxisDt = kReferenceAxisDt / 2.0;

/// @brief 確認類比輸入受限幅，且切換至離散輸入時解除類比模式。
void test_primary_axis_modes(Tests::Context& context)
{
	Systems::PrimaryControlState controls;
	// 確認類比軸超出上限時限幅
	Systems::set_pitch_axis_input(controls, 2.0);
	TEST_EXPECT_NEAR(context, controls.pitch.input, 1.0, kTolerance);
	TEST_EXPECT(context, controls.pitch.analog);
	TEST_EXPECT(context, controls.pitch.discrete == 0);

	// 確認鍵盤輸入切為離散模式
	Systems::set_pitch_discrete_input(controls, -1);
	TEST_EXPECT(context, !controls.pitch.analog);
	TEST_EXPECT(context, controls.pitch.discrete == -1);
}

/// @brief 核對油門軸正規化端點與反向選項。
void test_axis_normalization(Tests::Context& context)
{
	TEST_EXPECT_NEAR(context, Systems::normalize_throttle_axis(-1.0, false), 0.0, kTolerance);
	TEST_EXPECT_NEAR(context, Systems::normalize_throttle_axis(1.0, false), 1.0, kTolerance);
	TEST_EXPECT_NEAR(context, Systems::normalize_throttle_axis(-1.0, true), 1.0, kTolerance);
}

/// @brief 比較一個完整步長與兩個半步長的離散軸累進結果。
void test_virtual_axes_use_elapsed_time(Tests::Context& context)
{
	Systems::PrimaryControlState coarse;
	Systems::set_pitch_discrete_input(coarse, 1);
	Systems::set_roll_discrete_input(coarse, -1);
	Systems::set_yaw_discrete_input(coarse, 1);
	Systems::PrimaryControlState fine = coarse;

	// 以不同步長推進相同總時間
	coarse = Systems::update_primary_control_inputs(coarse, kReferenceAxisDt);
	fine = Systems::update_primary_control_inputs(fine, kHalfReferenceAxisDt);
	fine = Systems::update_primary_control_inputs(fine, kHalfReferenceAxisDt);

	// 核對三個控制軸的累進量
	TEST_EXPECT_NEAR(context, coarse.pitch.input, fine.pitch.input, kTolerance);
	TEST_EXPECT_NEAR(context, coarse.roll.input, fine.roll.input, kTolerance);
	TEST_EXPECT_NEAR(context, coarse.yaw.input, fine.yaw.input, kTolerance);
}

/// @brief 檢查初始左右油門、共同類比軸及單側鍵盤調整的依序效果。
void test_throttle_arbitration(Tests::Context& context)
{
	Systems::ThrottleInputState throttles;
	// 核對左右油門獨立初值
	Systems::reset_throttle_inputs(throttles, 0.25, 0.75);
	Systems::update_pilot_throttle_cmds(throttles);
	TEST_EXPECT_NEAR(context, throttles.left.pilot_cmd, 0.25, kTolerance);
	TEST_EXPECT_NEAR(context, throttles.right.pilot_cmd, 0.75, kTolerance);

	// 確認共用油門軸同時更新左右輸入
	Systems::set_common_throttle_axis(throttles, 0.0);
	Systems::update_pilot_throttle_cmds(throttles);
	TEST_EXPECT_NEAR(context, throttles.left.pilot_cmd, 0.5, kTolerance);
	TEST_EXPECT_NEAR(context, throttles.right.pilot_cmd, 0.5, kTolerance);

	// 確認左鍵盤油門從共同軸命令繼續調整
	Systems::step_left_keyboard_throttle(throttles, 0.1);
	Systems::update_pilot_throttle_cmds(throttles);
	TEST_EXPECT_NEAR(context, throttles.left.pilot_cmd, 0.6, kTolerance);
}

}

void run_input_system_tests(Tests::Context& context)
{
	test_primary_axis_modes(context);
	test_axis_normalization(context);
	test_virtual_axes_use_elapsed_time(context);
	test_throttle_arbitration(context);
}
