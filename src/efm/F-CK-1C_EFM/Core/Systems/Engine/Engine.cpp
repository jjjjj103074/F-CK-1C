#include "Engine.h"

#include "Common/CommandValue.h"
#include "../SystemPipeline.h"
#include "../SystemUpdateRates.h"

namespace Core
{
namespace Systems
{
Engine::Engine(const EngineConfig& config, StartMode start_mode)
    : config_(config)
{
	// 驗證引擎模型設定
	validate_engine_config(config_);

	// 套用飛行的啟動狀態
	configure_start(start_mode);

	// 彙整初始輸出
	refresh_outputs();
}

void Engine::configure_start(StartMode start_mode)
{
	switch (start_mode)
	{
	case StartMode::ColdGround:
		::Systems::configure_cold_start_engines(engines_, config_);
		break;
	case StartMode::HotGround:
		::Systems::configure_hot_ground_start_engines(engines_, config_);
		break;
	case StartMode::HotAir:
		::Systems::configure_hot_air_start_engines(engines_, config_);
		break;
	}
}

void Engine::setup(SystemSetup& setup)
{
	// 登錄引擎的定期輸入與輸出
	setup.update_rate_hz(kProjectDefinedFallbackUpdateRateHz);
	setup.read(AircraftDataKeys::kAircraftObservation);
	setup.read(AircraftDataKeys::kThrottleLeverSignal);
	setup.read(AircraftDataKeys::kFuelData);
	setup.publish(AircraftDataKeys::kEngineData, data_);
	setup.publish(AircraftDataKeys::kFuelDemand, fuel_demand_);

	// 登錄指令與損傷事件
	register_handlers(setup);
}

void Engine::register_handlers(SystemSetup& setup)
{
	// 登錄左右發及雙發開關指令
	const CommandId commands[] = { CommandId::SetBothEngines, CommandId::SetLeftEngine, CommandId::SetRightEngine };
	for (CommandId id : commands)
	{
		setup.register_command_handler(id,
		                               [this](const SystemActionContext&, const Command& command)
		                               {
			                               handle_command(command);
		                               });
	}

	// 分別登錄左右發的損傷處理
	setup.register_damage_handler(DamageArea::LeftEngine,
	                              [this](const SystemActionContext&, const DamageEvent& event)
	                              {
		                              apply_damage(event);
	                              });
	setup.register_damage_handler(DamageArea::RightEngine,
	                              [this](const SystemActionContext&, const DamageEvent& event)
	                              {
		                              apply_damage(event);
	                              });

	// 登錄修復處理
	setup.register_repair_handler(
	    [this](const SystemActionContext&, const RepairEvent& event)
	    {
		    repair(event);
	    });
}

void Engine::step(const SystemStepContext& context, const AircraftDataView& aircraft, SystemResult& result)
{
	// 取出引擎步進所需的飛機資料
	const AircraftObservation& observation = aircraft.read(AircraftDataKeys::kAircraftObservation);
	const FuelData& fuel = aircraft.read(AircraftDataKeys::kFuelData);
	step({ context.dt_s,
	       aircraft.read(AircraftDataKeys::kThrottleLeverSignal),
	       fuel.internal_fuel_kg,
	       observation.altitude_asl_m });

	// 發布引擎狀態與燃油需求
	result.publish(AircraftDataKeys::kEngineData, data_);
	result.publish(AircraftDataKeys::kFuelDemand, fuel_demand_);
}

const EngineData& Engine::step(const EngineFrameInput& input)
{
	// 套用左右發油門指令
	::Systems::apply_engine_throttle_commands(engines_,
	                                          input.throttle_levers.left_normalized,
	                                          input.throttle_levers.right_normalized);
	::Systems::clamp_engine_throttle_inputs(engines_);

	// 推進乾推力、後燃與尾噴管模型
	::Systems::update_dry_engine_channels(engines_, config_, input.dt_s);
	::Systems::update_afterburners(engines_, config_, input.dt_s);
	::Systems::update_nozzle_apertures(engines_, config_, input.dt_s);

	// 依損傷狀態調整兩台引擎的動力讀值
	::Systems::apply_engine_readout_integrity(engines_, left_integrity(), right_integrity());

	// 依機內油量與高度判定是否停機
	thrust_inhibited_ = ::Systems::should_shutdown_engines(input.internal_fuel_kg, input.altitude_asl_m);
	if (thrust_inhibited_)
	{
		::Systems::shutdown_engines(engines_, input.dt_s);
	}

	// 彙整步進後的引擎與耗油輸出
	refresh_outputs();
	return data_;
}

void Engine::refresh_outputs()
{
	// 計算兩台引擎的總耗油需求
	fuel_demand_.flow_rate_kg_s = ::Systems::command_fuel_flow({ engines_.left.throttle_output_normalized,
	                                                             engines_.right.throttle_output_normalized,
	                                                             engines_.left.afterburner_ratio_0_1,
	                                                             engines_.right.afterburner_ratio_0_1 },
	                                                           config_)
	                                  .flow_rate_kg_s;

	// 彙整兩台引擎及停機狀態的對外資料
	data_.left = { engines_.left.switch_on,
		           engines_.left.throttle_input_normalized,
		           engines_.left.throttle_output_normalized,
		           engines_.left.power_readout_normalized,
		           engines_.left.afterburner_ratio_0_1,
		           engines_.left.afterburner_lit,
		           engines_.left.nozzle_aperture_normalized,
		           left_integrity() };
	data_.right = { engines_.right.switch_on,
		            engines_.right.throttle_input_normalized,
		            engines_.right.throttle_output_normalized,
		            engines_.right.power_readout_normalized,
		            engines_.right.afterburner_ratio_0_1,
		            engines_.right.afterburner_lit,
		            engines_.right.nozzle_aperture_normalized,
		            right_integrity() };
	data_.thrust_inhibited = thrust_inhibited_;
}

void Engine::handle_command(const Command& command)
{
	// 將指令輸入換成引擎開關狀態
	const bool enabled = Common::command_value_is_pressed(command.value_normalized);

	// 依指令識別碼更新指定引擎
	switch (command.id)
	{
	case CommandId::SetBothEngines:
		::Systems::set_both_engine_switches(engines_, enabled);
		break;
	case CommandId::SetLeftEngine:
		::Systems::set_left_engine_switch(engines_, enabled);
		break;
	case CommandId::SetRightEngine:
		::Systems::set_right_engine_switch(engines_, enabled);
		break;
	default:
		break;
	}

	// 同步開關指令處理後的輸出
	refresh_outputs();
}

void Engine::apply_damage(const DamageEvent& event)
{
	// 更新事件所指引擎的局部完整度
	if (event.area == DamageArea::LeftEngine)
	{
		left_integrity_.apply(event.segment, event.integrity);
	}
	if (event.area == DamageArea::RightEngine)
	{
		right_integrity_.apply(event.segment, event.integrity);
	}

	// 同步損傷狀態
	refresh_outputs();
}

void Engine::repair(const RepairEvent& event)
{
	(void)event;
	// 恢復左右發各段完整度
	left_integrity_.reset();
	right_integrity_.reset();

	// 同步修復狀態
	refresh_outputs();
}

const EngineData& Engine::data() const
{
	return data_;
}

const FuelDemand& Engine::fuel_demand() const
{
	return fuel_demand_;
}

const ::Systems::EngineSystemState& Engine::state() const
{
	return engines_;
}

double Engine::left_integrity() const
{
	return left_integrity_.value();
}

double Engine::right_integrity() const
{
	return right_integrity_.value();
}
}
}
