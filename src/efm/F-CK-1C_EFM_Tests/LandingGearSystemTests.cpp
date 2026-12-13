#include "TestHarness.h"

#include "Core/Systems/LandingGear/LandingGear.h"
#include "Core/Systems/LandingGear/LandingGearModel.h"

namespace
{
constexpr double kTolerance = 1e-9;
constexpr double kFullIntegrity = 1.0;
constexpr double kNoseIntegrity = 0.5;
constexpr double kLeftMainIntegrity = 0.25;
constexpr double kRightMainIntegrity = 0.75;
constexpr double kYawInput = 0.4;
constexpr double kBrakeInput = 1.0;
constexpr double kFrameDt = 0.02;

/// @brief 驗證負方向的煞車軸輸入歸零而有效輸入保持不變。
void test_brake_axis_normalization(Tests::Context& context)
{
	TEST_EXPECT_NEAR(context, Systems::normalize_brake_axis(-1.0), 0.0, kTolerance);
	TEST_EXPECT_NEAR(context, Systems::normalize_brake_axis(0.5), 0.5, kTolerance);
}

/// @brief 驗證起落架放下命令使位置遞增，收起命令使其回到零。
void test_gear_actuator(Tests::Context& context)
{
	Systems::LandingGearSystemState landing_gear;
	Systems::set_gear(landing_gear, true);
	Systems::update_gear_position(landing_gear);
	TEST_EXPECT_NEAR(context, landing_gear.position_normalized, 0.001, kTolerance);

	Systems::set_gear(landing_gear, false);
	Systems::update_gear_position(landing_gear);
	TEST_EXPECT_NEAR(context, landing_gear.position_normalized, 0.0, kTolerance);
}

/// @brief 驗證地面與空中啟動的起落架初始位置及前輪轉向狀態。
void test_start_configuration(Tests::Context& context)
{
	Systems::LandingGearSystemState landing_gear;
	Systems::configure_ground_start_landing_gear(landing_gear);
	TEST_EXPECT(context, landing_gear.switch_down);
	TEST_EXPECT_NEAR(context, landing_gear.position_normalized, 1.0, kTolerance);
	TEST_EXPECT(context, landing_gear.wheels.nose_turn_enabled);

	// 比較空中啟動的初始狀態
	Systems::configure_air_start_landing_gear(landing_gear);
	TEST_EXPECT(context, !landing_gear.switch_down);
	TEST_EXPECT_NEAR(context, landing_gear.position_normalized, 0.0, kTolerance);
	TEST_EXPECT(context, !landing_gear.wheels.nose_turn_enabled);
}

/// @brief 驗證各起落架段的完整度獨立縮放轉向或煞車，修復後還原。
void test_damage_scales_owned_equipment_and_repair_restores_it(Tests::Context& context)
{
	Core::Systems::LandingGear landing_gear(Core::StartMode::HotGround, Core::Systems::fck1c_landing_gear_config());
	landing_gear.handle_command({ Core::CommandId::SetLeftBrake, kBrakeInput });
	landing_gear.handle_command({ Core::CommandId::SetRightBrake, kBrakeInput });
	const Core::Systems::LandingGearFrameInput input = { 0.0, 0.0, kFrameDt, 0.0, kYawInput };
	const Core::LandingGearData healthy = landing_gear.step(input);
	TEST_EXPECT(context, healthy.nose_wheel_steering_normalized != 0.0);

	landing_gear.apply_damage({ Core::DamageArea::LandingGear,
	                            Core::landing_gear_segment_index(Core::LandingGearDamageSegment::Nose),
	                            kNoseIntegrity });
	landing_gear.apply_damage({ Core::DamageArea::LandingGear,
	                            Core::landing_gear_segment_index(Core::LandingGearDamageSegment::LeftMain),
	                            kLeftMainIntegrity });
	landing_gear.apply_damage({ Core::DamageArea::LandingGear,
	                            Core::landing_gear_segment_index(Core::LandingGearDamageSegment::RightMain),
	                            kRightMainIntegrity });
	const Core::LandingGearData damaged = landing_gear.data();
	TEST_EXPECT_NEAR(context,
	                 damaged.nose_wheel_steering_normalized,
	                 healthy.nose_wheel_steering_normalized * kNoseIntegrity,
	                 kTolerance);
	TEST_EXPECT_NEAR(context,
	                 damaged.brake_left_normalized,
	                 healthy.brake_left_normalized * kLeftMainIntegrity,
	                 kTolerance);
	TEST_EXPECT_NEAR(context,
	                 damaged.brake_right_normalized,
	                 healthy.brake_right_normalized * kRightMainIntegrity,
	                 kTolerance);

	// 修復起落架並與受損前的輸出比較
	landing_gear.repair({});
	const Core::LandingGearData repaired = landing_gear.data();
	TEST_EXPECT_NEAR(context,
	                 repaired.nose_wheel_steering_normalized,
	                 healthy.nose_wheel_steering_normalized,
	                 kTolerance);
	TEST_EXPECT_NEAR(context, repaired.brake_left_normalized, healthy.brake_left_normalized, kTolerance);
	TEST_EXPECT_NEAR(context, repaired.brake_right_normalized, healthy.brake_right_normalized, kTolerance);
}
}

void run_landing_gear_system_tests(Tests::Context& context)
{
	test_brake_axis_normalization(context);
	test_gear_actuator(context);
	test_start_configuration(context);
	test_damage_scales_owned_equipment_and_repair_restores_it(context);
}
