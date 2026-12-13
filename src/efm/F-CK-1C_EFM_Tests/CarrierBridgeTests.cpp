#include "TestHarness.h"

#include "DcsBridge/Internal/CarrierBridge.h"

namespace
{
constexpr double kTolerance = 1e-6;
constexpr double kReferenceThrustN = 25000.0;
constexpr double kLaunchThresholdThrottle = 0.99;
constexpr double kFullThrottle = 1.0;
constexpr double kExpectedLaunchDelayS = 2.0;
constexpr double kExpectedAddedVelocityMps = 80.0;
constexpr float kArmedPhase = 1.0F;
constexpr float kStartedPhase = 2.0F;
constexpr float kFinishedPhase = 3.0F;
constexpr float kUnknownPhase = 1.5F;

/// @brief 建立帶指定階段值的彈射模擬事件。
ed_fm_simulation_event carrier_phase_event(float phase)
{
	ed_fm_simulation_event event = {};
	event.event_type = ED_FM_EVENT_CARRIER_CATAPULT;
	event.event_params[0] = phase;
	return event;
}

/// @brief 確認只有就緒狀態且油門超過門檻時會取出一次彈射事件，並核對其參數。
void test_carrier_launch_pop(Tests::Context& context)
{
	DcsBridge::Internal::CarrierBridge bridge({ kReferenceThrustN });
	ed_fm_simulation_event output = {};
	TEST_EXPECT(context, !bridge.pop_event({ kFullThrottle }, output));

	// 驗證就緒狀態的油門啟動門檻
	const ed_fm_simulation_event armed = carrier_phase_event(kArmedPhase);
	TEST_EXPECT(context, !bridge.push_event(armed));
	TEST_EXPECT(context, !bridge.pop_event({ kLaunchThresholdThrottle }, output));
	TEST_EXPECT(context, bridge.pop_event({ kFullThrottle }, output));

	// 核對彈射事件的階段、延遲、速度與推力
	TEST_EXPECT(context, output.event_type == ED_FM_EVENT_CARRIER_CATAPULT);
	TEST_EXPECT_NEAR(context, output.event_params[0], kArmedPhase, kTolerance);
	TEST_EXPECT_NEAR(context, output.event_params[1], kExpectedLaunchDelayS, kTolerance);
	TEST_EXPECT_NEAR(context, output.event_params[2], kExpectedAddedVelocityMps, kTolerance);
	TEST_EXPECT_NEAR(context, output.event_params[3], kReferenceThrustN, kTolerance);

	// 確認彈射事件只能取出一次
	TEST_EXPECT(context, !bridge.pop_event({ kFullThrottle }, output));
}

/// @brief 確認已開始、已完成及重設狀態都不會再取出彈射事件。
void test_carrier_push_phases_and_reset(Tests::Context& context)
{
	DcsBridge::Internal::CarrierBridge bridge({ kReferenceThrustN });
	ed_fm_simulation_event output = {};
	TEST_EXPECT(context, !bridge.push_event(carrier_phase_event(kArmedPhase)));
	TEST_EXPECT(context, !bridge.push_event(carrier_phase_event(kStartedPhase)));
	TEST_EXPECT(context, !bridge.pop_event({ kFullThrottle }, output));
	TEST_EXPECT(context, !bridge.push_event(carrier_phase_event(kFinishedPhase)));
	TEST_EXPECT(context, !bridge.pop_event({ kFullThrottle }, output));

	// 確認重設會解除彈射就緒狀態
	TEST_EXPECT(context, !bridge.push_event(carrier_phase_event(kArmedPhase)));
	bridge.reset();
	TEST_EXPECT(context, !bridge.pop_event({ kFullThrottle }, output));
}

/// @brief 確認非彈射事件與未知階段均不產生可取出的事件。
void test_non_carrier_event_is_ignored(Tests::Context& context)
{
	DcsBridge::Internal::CarrierBridge bridge({ kReferenceThrustN });
	ed_fm_simulation_event input = {};
	ed_fm_simulation_event output = {};
	TEST_EXPECT(context, !bridge.push_event(input));
	TEST_EXPECT(context, !bridge.pop_event({ kFullThrottle }, output));
	TEST_EXPECT(context, !bridge.push_event(carrier_phase_event(kUnknownPhase)));
	TEST_EXPECT(context, !bridge.pop_event({ kFullThrottle }, output));
}
}

void run_carrier_bridge_tests(Tests::Context& context)
{
	test_carrier_launch_pop(context);
	test_carrier_push_phases_and_reset(context);
	test_non_carrier_event_is_ignored(context);
}
