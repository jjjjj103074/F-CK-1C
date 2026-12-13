#include "PropulsionDiagnostics.h"

#include "Common/CommandValue.h"
#include "../SystemPipeline.h"
#include "../SystemUpdateRates.h"

namespace Core
{
namespace Systems
{
void PropulsionDiagnostics::setup(SystemSetup& setup)
{
	// 宣告推力切斷測試的除錯通道
	thrust_cut_debug_ = setup.declare_debug_channel<bool>({ "propulsion_test_thrust_cut_requested",
	                                                        "Propulsion Test Thrust Cut",
	                                                        DebugTelemetryValueType::Boolean,
	                                                        "",
	                                                        "Developer-only propulsion test intent." });

	// 登錄測試意圖的發布頻率與初值
	setup.update_rate_hz(kProjectDefinedFallbackUpdateRateHz);
	setup.publish(AircraftDataKeys::kPropulsionTestIntent, intent_);

	// 登錄測試開關指令及處理後的遙測
	const CommandId commands[] = { CommandId::ToggleThrustCutTest,
		                           CommandId::EnableThrustCutTest,
		                           CommandId::DisableThrustCutTest };
	for (CommandId id : commands)
	{
		setup.register_command_handler(id,
		                               [this](const SystemActionContext& context, const Command& command)
		                               {
			                               handle_command(command);
			                               thrust_cut_debug_.publish(context.simulation_time,
			                                                         intent_.thrust_cut_requested);
		                               });
	}

	// 發布遙測初值
	thrust_cut_debug_.publish({}, intent_.thrust_cut_requested);
}

void PropulsionDiagnostics::step(const SystemStepContext& context, const AircraftDataView&, SystemResult& result)
{
	// 發布推力切斷測試意圖
	result.publish(AircraftDataKeys::kPropulsionTestIntent, intent_);

	// 回報排定時間的測試遙測
	thrust_cut_debug_.publish(context.scheduled_time, intent_.thrust_cut_requested);
}

void PropulsionDiagnostics::handle_command(const Command& command)
{
	// 過濾未按下的輸入
	if (!Common::command_value_is_pressed(command.value_normalized))
	{
		return;
	}

	// 依指定操作更新測試開關
	switch (command.id)
	{
	case CommandId::ToggleThrustCutTest:
		intent_.thrust_cut_requested = !intent_.thrust_cut_requested;
		break;
	case CommandId::EnableThrustCutTest:
		intent_.thrust_cut_requested = true;
		break;
	case CommandId::DisableThrustCutTest:
		intent_.thrust_cut_requested = false;
		break;
	default:
		break;
	}
}

const PropulsionTestIntent& PropulsionDiagnostics::intent() const
{
	return intent_;
}
}
}
