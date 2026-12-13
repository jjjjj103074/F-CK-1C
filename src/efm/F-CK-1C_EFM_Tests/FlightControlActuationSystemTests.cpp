#include "SystemPipelineTestFixture.h"

#include "Common/Units.h"
#include "Core/Systems/FlightControlActuationSystem/FlightControlActuationSystem.h"
#include "Core/Systems/SystemUpdateRates.h"

#include <chrono>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace
{
using namespace Core;
using namespace Core::Systems;
using namespace SystemPipelineTest;

constexpr double kTolerance = 1.0e-9;
constexpr double kFullCommand = 1.0;
constexpr double kOvertravelCommand = 2.0;
constexpr double kActuatorDt = 1.0 / 256.0;
constexpr int kStopReachStepCount = 512;
constexpr SystemScheduledTime kActuatorPeriod = std::chrono::nanoseconds(3'906'250);

static_assert(kFlightControlActuationProjectUpdateRateHz == 256,
              "The project-defined actuation integration rate must remain 256 Hz.");
static_assert(std::is_same<decltype(fck1c_flight_control_actuation_system_config()),
                           const FlightControlActuationSystemConfig&>::value,
              "Production actuation configuration must be read-only.");

/// @brief 回傳指定的致動器設定在建立系統項目時是否遭到拒絕。
bool rejects_invalid_config(FlightControlActuationSystemConfig config)
{
	try
	{
		(void)make_flight_control_actuation_system_entry(config);
	}
	catch (const std::invalid_argument&)
	{
		return true;
	}
	return false;
}

/// @brief 驗證使用的舵面角度與角速度設定已換成弧度單位。
void test_production_config_uses_radians(Tests::Context& context)
{
	const auto& config = fck1c_flight_control_actuation_system_config();
	TEST_EXPECT_NEAR(context, config.symmetric_stabilator.maximum_deflection_rad, Common::rad(25.0), kTolerance);
	TEST_EXPECT_NEAR(context, config.differential_flaperon.rate_limit_rad_s, Common::rad(110.0), kTolerance);
	TEST_EXPECT_NEAR(context, config.rudder.maximum_deflection_rad, Common::rad(30.0), kTolerance);
}

/// @brief 驗證零角速率限制與非有限時間常數都不能用於建立致動系統。
void test_invalid_config_is_rejected(Tests::Context& context)
{
	auto config = fck1c_flight_control_actuation_system_config();
	config.symmetric_stabilator.rate_limit_rad_s = 0.0;
	TEST_EXPECT(context, rejects_invalid_config(config));
	config = fck1c_flight_control_actuation_system_config();
	config.rudder.lag_time_constant_s = std::numeric_limits<double>::quiet_NaN();
	TEST_EXPECT(context, rejects_invalid_config(config));
}

/// @brief 驗證致動器從移動時的速率限制過渡到停止後的位置限制。
void test_actuator_owns_physical_dynamics(Tests::Context& context)
{
	FlightControlActuationSystem system(fck1c_flight_control_actuation_system_config());
	const FlightControlActuatorState& first = system.update({ kFullCommand, 0.0, 0.0 }, kActuatorDt);
	TEST_EXPECT(context, first.symmetric_stabilator.position_rad > 0.0);
	TEST_EXPECT(context,
	            first.symmetric_stabilator.position_rad <
	                fck1c_flight_control_actuation_system_config().symmetric_stabilator.maximum_deflection_rad);
	TEST_EXPECT(context, first.symmetric_stabilator.rate_rad_s > 0.0);
	TEST_EXPECT(context, first.symmetric_stabilator.saturated);
	TEST_EXPECT(context, first.symmetric_stabilator.rate_limited);
	TEST_EXPECT(context, first.symmetric_stabilator.position_limit == FlightControlPositionLimit::None);
	TEST_EXPECT(context, !first.symmetric_stabilator.at_position_limit);

	// 確認持續越界需求受正向行程限制
	for (int step = 0; step < kStopReachStepCount; ++step)
	{
		(void)system.update({ kOvertravelCommand, 0.0, 0.0 }, kActuatorDt);
	}
	const FlightControlActuatorState& limited = system.state();
	TEST_EXPECT(context, limited.symmetric_stabilator.saturated);
	TEST_EXPECT(context, !limited.symmetric_stabilator.rate_limited);
	TEST_EXPECT(context, limited.symmetric_stabilator.at_position_limit);
	TEST_EXPECT(context, limited.symmetric_stabilator.position_limit == FlightControlPositionLimit::Positive);
	TEST_EXPECT(context, limited.any_saturated);
}

/// @brief 驗證三軸的正負需求依各自名義行程換算，不混用行程或反轉方向。
void test_normalized_demand_to_physical_travel(Tests::Context& context)
{
	const FlightControlActuationSystemConfig config = { { 0.2, 10.0, 0.01 }, { 0.3, 10.0, 0.01 }, { 0.4, 10.0, 0.01 } };
	for (double demand : { -1.0, -0.5, 0.0, 0.5, 1.0 })
	{
		FlightControlActuationSystem system(config);
		// 固定需求推進至穩定位置，將名義行程換算與暫態動態分開驗證。
		for (int step = 0; step < 8; ++step)
			(void)system.update({ demand, -demand, demand }, 1.0);
		const auto& state = system.state();
		TEST_EXPECT_NEAR(context,
		                 state.symmetric_stabilator.position_rad,
		                 demand * config.symmetric_stabilator.maximum_deflection_rad,
		                 kTolerance);
		TEST_EXPECT_NEAR(context,
		                 state.differential_flaperon.position_rad,
		                 -demand * config.differential_flaperon.maximum_deflection_rad,
		                 kTolerance);
		TEST_EXPECT_NEAR(context, state.rudder.position_rad, demand * config.rudder.maximum_deflection_rad, kTolerance);
	}
}

/// @brief 回傳發布固定舵面需求的測試系統項目。
SystemEntry command_source()
{
	const SystemDefinition source = { "actuator_command_source",
		                              [](SystemSetup& setup)
		                              {
		                                  setup.publish(AircraftDataKeys::kFlightControlActuatorCommand,
		                                                actuator_command(kFullCommand));
		                              },
		                              no_step() };
	return entry(source);
}

/// @brief 驗證第一個致動週期到期前後的位置差異。
void test_pipeline_runs_actuator_at_256_hz(Tests::Context& context)
{
	SystemPipeline pipeline(
	    flight_setup(),
	    { command_source(),
	      make_flight_control_actuation_system_entry(fck1c_flight_control_actuation_system_config()) });
	const FrameInput frame;
	const AircraftObservation observation;

	// 推進至第一個週期前一奈秒
	const auto before = step_pipeline_to(pipeline, frame, observation, kActuatorPeriod - std::chrono::nanoseconds(1));
	TEST_EXPECT_NEAR(context,
	                 before.read(AircraftDataKeys::kFlightControlActuatorState).symmetric_stabilator.position_rad,
	                 0.0,
	                 kTolerance);

	// 推進至第一個致動週期並確認舵面開始位移
	const auto after = step_pipeline_to(pipeline, frame, observation, kActuatorPeriod);
	TEST_EXPECT(context,
	            after.read(AircraftDataKeys::kFlightControlActuatorState).symmetric_stabilator.position_rad > 0.0);
}
}

void run_flight_control_actuation_system_tests(Tests::Context& context)
{
	test_production_config_uses_radians(context);
	test_invalid_config_is_rejected(context);
	test_actuator_owns_physical_dynamics(context);
	test_normalized_demand_to_physical_travel(context);
	test_pipeline_runs_actuator_at_256_hz(context);
}
