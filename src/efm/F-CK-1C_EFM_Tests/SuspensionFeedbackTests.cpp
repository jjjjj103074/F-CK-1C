#include "TestHarness.h"

#include "Core/Systems/LandingGear/SuspensionFeedback.h"

namespace
{
constexpr double kTolerance = 1e-6;

/// @brief 核對有效輪位的可用性、載荷旗標和力向量模長，並拒絕超出範圍的輪位。
void test_feedback_value_input(Tests::Context& context)
{
	Core::Systems::SuspensionFeedbackState state;
	const bool updated = Core::Systems::update_suspension_feedback(state, { 1, 0.2, Common::Vec3(3.0, 4.0, 0.0) });
	TEST_EXPECT(context, updated);
	TEST_EXPECT(context, state.feedback_valid[1]);
	TEST_EXPECT(context, state.weight_on_wheel[1]);
	TEST_EXPECT_NEAR(context, state.force_magnitude_n[1], 5.0, kTolerance);

	// 拒絕超出輪位範圍的回饋
	TEST_EXPECT(context, !Core::Systems::update_suspension_feedback(state, { 3, 0.0, {} }));
}
}

void run_suspension_feedback_tests(Tests::Context& context)
{
	test_feedback_value_input(context);
}
