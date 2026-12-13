#pragma once

#include "TestHarness.h"
#include "DebugTelemetryTestSupport.h"
#include "../F-CK-1C_EFM/Core/Diagnostics/ExecutionError.h"
#include "../F-CK-1C_EFM/Core/Simulation/AircraftState.h"
#include "../F-CK-1C_EFM/Core/Systems/SystemPipeline.h"

#include <chrono>
#include <cstdio>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace SystemPipelineTest
{
inline constexpr double kNeutralAxis = 0.0;
inline constexpr std::uint32_t kTestUpdateRateHz = 64;
inline constexpr Core::Systems::SystemScheduledTime kTestUpdatePeriod = std::chrono::nanoseconds(15'625'000);

using SetupAction = std::function<void(Core::Systems::SystemSetup&)>;
using StepAction = std::function<void(const Core::Systems::AircraftDataView&, Core::Systems::SystemResult&)>;
using TimedStepAction = std::function<void(const Core::Systems::SystemStepContext&,
                                           const Core::Systems::AircraftDataView&,
                                           Core::Systems::SystemResult&)>;

struct SystemDefinition
{
	std::string id;
	SetupAction setup;
	StepAction step;
	std::optional<std::uint32_t> update_rate_hz = kTestUpdateRateHz;
	TimedStepAction timed_step;
};

class CallbackSystem final : public Core::Systems::System
{
public:
	/// @brief 保存測試系統定義提供的設定與更新回呼。
	explicit CallbackSystem(const SystemDefinition& definition)
	    : setup_(definition.setup),
	      step_(definition.step),
	      update_rate_hz_(definition.update_rate_hz),
	      timed_step_(definition.timed_step)
	{
	}

	/// @brief 依測試定義宣告選用更新率，再執行資料與處理器的設定回呼。
	void setup(Core::Systems::SystemSetup& setup) override
	{
		if (update_rate_hz_)
		{
			setup.update_rate_hz(*update_rate_hz_);
		}
		setup_(setup);
	}

	/// @brief 以排程時間和資料快照執行測試回呼，並將結果寫入管線。
	void step(const Core::Systems::SystemStepContext& context,
	          const Core::Systems::AircraftDataView& aircraft,
	          Core::Systems::SystemResult& result) override
	{
		if (timed_step_)
		{
			timed_step_(context, aircraft, result);
			return;
		}
		step_(aircraft, result);
	}

private:
	SetupAction setup_;
	StepAction step_;
	std::optional<std::uint32_t> update_rate_hz_;
	TimedStepAction timed_step_;
};

/// @brief 回傳以指定識別碼和回呼建立測試系統的目錄項目。
inline Core::Systems::SystemEntry entry(const SystemDefinition& definition)
{
	return { definition.id,
		     [definition](const Core::Systems::FlightSetupContext&)
		     {
		         return std::make_unique<CallbackSystem>(definition);
		     } };
}

/// @brief 回傳熱地面啟動且關閉除錯遙測的測試設定。
inline Core::Systems::FlightSetupContext flight_setup()
{
	return { Core::StartMode::HotGround, {}, {}, Tests::disabled_debug_telemetry() };
}

/// @brief 以指定影格與觀測資料將管線推進一個固定測試週期，回傳提交後快照。
inline Core::Systems::AircraftDataSnapshot step_pipeline(Core::Systems::SystemPipeline& pipeline,
                                                         const Core::FrameInput& frame,
                                                         const Core::AircraftObservation& observation)
{
	return pipeline.step({ frame, observation, pipeline.advanced_through() + kTestUpdatePeriod });
}

/// @brief 以指定影格及觀測資料推進至目標時間，回傳提交後的快照。
inline Core::Systems::AircraftDataSnapshot step_pipeline_to(Core::Systems::SystemPipeline& pipeline,
                                                            const Core::FrameInput& frame,
                                                            const Core::AircraftObservation& observation,
                                                            Core::Systems::SystemScheduledTime target_time)
{
	return pipeline.step({ frame, observation, target_time });
}

/// @brief 以預設影格與觀測資料將管線推進一個固定測試週期，回傳提交後快照。
inline Core::Systems::AircraftDataSnapshot step_pipeline(Core::Systems::SystemPipeline& pipeline)
{
	const Core::FrameInput frame;
	const Core::AircraftObservation observation;
	return step_pipeline(pipeline, frame, observation);
}

/// @brief 建立指定目錄的管線，回傳是否收到設定階段的執行錯誤。
inline bool construction_throws(const std::vector<Core::Systems::SystemEntry>& catalog)
{
	try
	{
		Core::Systems::SystemPipeline pipeline(flight_setup(), catalog);
	}
	catch (const Core::ExecutionError& error)
	{
		return error.details().operation == "setup";
	}
	return false;
}

/// @brief 執行指定動作，回傳是否拋出標準例外。
template <typename Action> bool action_throws(const Action& action)
{
	try
	{
		action();
	}
	catch (const std::exception&)
	{
		return true;
	}
	return false;
}

/// @brief 執行動作並核對執行錯誤的來源類型、名稱、操作及原因。
template <typename Action>
void expect_execution_error(Tests::Context& context, const Action& action, const Core::ExecutionErrorDetails& expected)
{
	bool caught = false;
	try
	{
		action();
	}
	catch (const Core::ExecutionError& error)
	{
		caught = true;
		const Core::ExecutionErrorDetails& actual = error.details();
		if (actual.owner_type != expected.owner_type || actual.owner != expected.owner ||
		    actual.operation != expected.operation || actual.reason != expected.reason)
		{
			std::printf("ExecutionError expected [%s/%s/%s], actual [%s/%s/%s]\n",
			            expected.owner.c_str(),
			            expected.operation.c_str(),
			            expected.reason.c_str(),
			            actual.owner.c_str(),
			            actual.operation.c_str(),
			            actual.reason.c_str());
		}

		// 分別核對錯誤歸屬、操作及原因
		TEST_EXPECT(context, actual.owner_type == expected.owner_type);
		TEST_EXPECT(context, actual.owner == expected.owner);
		TEST_EXPECT(context, actual.operation == expected.operation);
		TEST_EXPECT(context, actual.reason == expected.reason);
	}
	TEST_EXPECT(context, caught);
}

/// @brief 回傳指定對稱平尾需求且其他軸中立的致動器指令。
inline Core::FlightControlActuatorCommand actuator_command(double symmetric_stabilator_rad)
{
	return { symmetric_stabilator_rad, kNeutralAxis, kNeutralAxis };
}

/// @brief 回傳指定對稱平尾角度且其他欄位採預設值的致動器狀態。
inline Core::FlightControlActuatorState actuator_state(double symmetric_stabilator_rad)
{
	Core::FlightControlActuatorState state;
	state.symmetric_stabilator.position_rad = symmetric_stabilator_rad;
	return state;
}

/// @brief 回傳不寫入任何管線結果的更新回呼。
inline StepAction no_step()
{
	return [](const Core::Systems::AircraftDataView&, Core::Systems::SystemResult&)
	{
	};
}
}
