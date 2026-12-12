#include "MissionComputer.h"

#include "../SystemPipeline.h"
#include "../SystemUpdateRates.h"
#include "Common/CommandValue.h"
#include "Common/StoresQueries.h"
#include "Common/MissileSelection.h"

#include <stdexcept>

namespace
{
// 主保險事件通知火控，模式事件依 group 順序套用選站與火控配置。
constexpr sigslot::group_id kFireControlArmOrder = 0;
constexpr sigslot::group_id kStoresModeOrder = 0;
constexpr sigslot::group_id kFireControlModeOrder = 1;
}

namespace Core::Systems
{
MissionComputer::MissionComputer()
    : stores_commands_(external_actions_),
      radar_requests_(external_actions_),
      system_monitor_(input_output_data_, system_status_tables_.health),
      failure_manager_(system_status_tables_.health, system_status_tables_.failure_response),
      stores_management_(input_output_data_.input, stores_data_, stores_events_, stores_commands_, external_actions_),
      fire_control_(mode_data_,
                    input_output_data_.input.radar,
                    stores_data_.selected_weapon,
                    stores_data_.weapon_use,
                    fire_control_data_,
                    radar_requests_,
                    stores_commands_),
      mode_management_(mode_data_, mode_events_),
      sensor_of_interest_(mode_data_, input_output_data_.input.display, sensor_of_interest_data_),
      executive_(executive_tables_,
                 { { "stores_management.step",
                     Mc::TaskFrequency(kMissionComputerProjectUpdateRateHz),
                     stores_management_,
                     &Mc::StoresManagement::step },
                   { "fire_control.step",
                     Mc::TaskFrequency(kMissionComputerProjectUpdateRateHz),
                     fire_control_,
                     &Mc::FireControl::step },
                   { "system_monitor.step",
                     Mc::TaskFrequency(kMissionComputerProjectUpdateRateHz),
                     system_monitor_,
                     &Mc::SystemMonitor::step },
                   { "failure_manager.step",
                     Mc::TaskFrequency(kMissionComputerProjectUpdateRateHz),
                     failure_manager_,
                     &Mc::FailureManager::step } }),
      startup_and_restart_(executive_, system_status_tables_.lifecycle)
{
	// 入口排入要求後，同步派送就緒動作，再返回呼叫端。
	stores_commands_connection_ = stores_commands_.commands_available.connect(
	    [this]()
	    {
		    stores_management_.dispatch();
	    });
	// 組裝本台 MC 的主保險與模式事件訂閱。
	fire_control_arm_connection_ = mode_events_.master_arm_selected.connect(
	    [this](const Mc::MasterArmSelected& event)
	    {
		    fire_control_.on_master_arm_selected(event);
		    stores_management_.dispatch();
	    },
	    kFireControlArmOrder);
	fire_control_mode_connection_ = mode_events_.operating_mode_selected.connect(
	    [this](const Mc::OperatingModeSelected& event)
	    {
		    fire_control_.on_operating_mode_selected(event);
	    },
	    kFireControlModeOrder);
	stores_mode_connection_ = mode_events_.operating_mode_selected.connect(
	    [this](const Mc::OperatingModeSelected& event)
	    {
		    stores_commands_.submit(Mc::SelectStoresForMode{ event.selected.operating_mode() });
		    stores_management_.dispatch();
	    },
	    kStoresModeOrder);
	startup_and_restart_.start();
}

void MissionComputer::set_powered(bool powered) noexcept
{
	powered_ = powered;
}

bool MissionComputer::powered() const noexcept
{
	return powered_;
}

void MissionComputer::setup(SystemSetup& setup)
{
	// MC 以 32 Hz 更新。
	setup.update_rate_hz(kMissionComputerProjectUpdateRateHz);
	setup.read(AircraftDataKeys::kFrameInput);
	setup.read(AircraftDataKeys::kRadarSnapshot);
	setup.read(AircraftDataKeys::kCountermeasureSnapshot);
	setup.publish(AircraftDataKeys::kCountermeasureRequests, CountermeasureRequests{});
	setup.read(AircraftDataKeys::kDisplaySnapshot);
	sensor_control_telemetry_.setup(setup);
	setup.publish(AircraftDataKeys::kRadarRequests, RadarRequests{});
	setup.publish(AircraftDataKeys::kMissionComputerSnapshot, input_output_data_.output.combat_avionics);
	// 各類指令先進入同一 FIFO，待本 tick 讀取觀測後才執行，保留跨元件的操作順序。
	const CommandId mode_commands[] = { CommandId::SetMasterArmOn,      CommandId::SetMasterArmOff,
		                                CommandId::SetMasterArmSim,     CommandId::SelectNavigationMode,
		                                CommandId::SelectDogfightMode,  CommandId::SelectMissileOverride,
		                                CommandId::SelectAirToAirMode,  CommandId::SelectAirToGroundMode,
		                                CommandId::SelectOverrideCenter };
	for (CommandId id : mode_commands)
	{
		setup.register_command_handler(id,
		                               [this](const SystemActionContext&, const Command& command)
		                               {
			                               input_output_data_.input.pending_commands.push_back(
			                                   { Mc::MissionCommandTarget::Mode, command });
		                               });
	}
	const CommandId countermeasure_commands[] = { CommandId::StartCmsForward,
		                                          CommandId::StartCmsAft,
		                                          CommandId::StartCmsLeft,
		                                          CommandId::StartCmsRight,
		                                          CommandId::PressCms };
	for (CommandId id : countermeasure_commands)
	{
		setup.register_command_handler(id,
		                               [this](const SystemActionContext&, const Command& command)
		                               {
			                               input_output_data_.input.pending_commands.push_back(
			                                   { Mc::MissionCommandTarget::Countermeasure, command });
		                               });
	}
	const CommandId fire_control_commands[] = { CommandId::SetTriggerFirstStage, CommandId::SetTriggerSecondStage,
		                                        CommandId::SetWeaponRelease,     CommandId::SetMissileUncage,
		                                        CommandId::ToggleMissileUncage,  CommandId::SetMissileStep,
		                                        CommandId::CycleIrSeekerMode };
	for (CommandId id : fire_control_commands)
	{
		setup.register_command_handler(id,
		                               [this](const SystemActionContext&, const Command& command)
		                               {
			                               input_output_data_.input.pending_commands.push_back(
			                                   { Mc::MissionCommandTarget::FireControl, command });
		                               });
	}
	const CommandId sensor_commands[] = { CommandId::SetTmsUp,      CommandId::PressTmsDown, CommandId::PressTmsLeft,
		                                  CommandId::PressTmsRight, CommandId::PressDmsUp,   CommandId::PressDmsDown };
	for (CommandId id : sensor_commands)
		setup.register_command_handler(id,
		                               [this](const SystemActionContext&, const Command& command)
		                               {
			                               input_output_data_.input.pending_commands.push_back(
			                                   { Mc::MissionCommandTarget::SensorControl, command });
		                               });
}

void MissionComputer::step(const SystemStepContext& context, const AircraftDataView& aircraft, SystemResult& result)
{
	if (!powered_)
	{
		return;
	}

	read_inputs(context, aircraft);
	sensor_of_interest_.refresh();
	stores_management_.prepare(context.input_time);
	consume_commands();
	executive_.step(context.scheduled_time);
	stores_management_.dispatch();
	publish_outputs(result);
	sensor_control_telemetry_.publish(context.scheduled_time,
	                                  mode_data_,
	                                  input_output_data_.input.display,
	                                  sensor_of_interest_data_,
	                                  fire_control_data_.targeting,
	                                  input_output_data_.input.radar);
}

void MissionComputer::read_inputs(const SystemStepContext& context, const AircraftDataView& aircraft)
{
	input_output_data_.input.cockpit = aircraft.read(AircraftDataKeys::kFrameInput).cockpit;
	input_output_data_.input.observed_at = context.input_time;
	input_output_data_.input.radar = aircraft.read(AircraftDataKeys::kRadarSnapshot);
	input_output_data_.input.display = aircraft.read(AircraftDataKeys::kDisplaySnapshot);
	countermeasure_control_.acknowledge(aircraft.read(AircraftDataKeys::kCountermeasureSnapshot).accepted_sequence);
	const MissionAdapterObservation& adapter = input_output_data_.input.cockpit.mission_adapter;
	if (adapter.available)
	{
		external_actions_.acknowledge(
		    input_output_data_.input.cockpit.external_action_feedback.mission_acknowledged_through);
	}
}

void MissionComputer::publish_outputs(SystemResult& result)
{
	CombatAvionicsSnapshot& output = input_output_data_.output.combat_avionics;
	output.status = { true, output.status.revision + 1 };
	// 模式由獨立快照對外發布；Bridge 仍映射到原有座艙參數名稱與數值。
	output.mode.status = output.status;
	output.sensor_of_interest = sensor_of_interest_data_;
	output.fire_control.status = output.status;
	output.mode.master_arm_mode = mode_data_.master_arm;
	output.mode.master_mode = mode_data_.master_mode;
	output.mode.override_mode = mode_data_.override_mode;
	output.mode.operating_mode = mode_data_.operating_mode();
	output.fire_control.air_to_air_submode = fire_control_data_.targeting.acquisition_mode;
	output.fire_control.target_designation = fire_control_data_.targeting.designation;
	output.mode.dogfight_mode = mode_data_.override_mode == OverrideMode::Dogfight;
	output.fire_control.gun_fire_requested = fire_control_data_.weapon.gun_requested;
	output.fire_control.gun_firing_indication = fire_control_data_.weapon.gun_firing_indication;
	output.fire_control.pickle_requested = fire_control_data_.weapon.pickle_requested;
	output.fire_control.missile_uncage_selected = stores_data_.seeker_control.uncaged;
	output.fire_control.uncage_button_held = fire_control_data_.weapon.uncage_button_held;
	output.fire_control.release_state = fire_control_data_.weapon.release_state;
	output.stores.status = output.status;
	output.stores.inventory = stores_data_.inventory;
	const auto missiles = Mc::count_missiles(stores_data_.inventory, { WeaponRole::AirToAir, {} });
	output.stores.air_to_air_missile_count = missiles.count;
	output.stores.air_to_air_missile_count_complete = missiles.complete;
	output.stores.gun_ammunition = stores_data_.gun_ammunition;
	output.stores.gun_count = stores_data_.gun_ammunition.count.value_or(0);
	output.stores.selection = stores_data_.selection;
	auto& group = output.stores.selected_missile_group;
	group = {};
	const auto selected = stores_data_.selection.acknowledged_station;
	if (stores_data_.inventory.observation.available && !stores_data_.selection.pending() && selected &&
	    *selected >= 0 && static_cast<std::size_t>(*selected) < stores_data_.inventory.stations.size())
	{
		const auto& station = stores_data_.inventory.stations[*selected];
		if (station.observation.available && station.configuration == StoreConfiguration::Equipped)
		{
			const auto count = Mc::count_selected_missile_group(stores_data_.inventory, *selected);
			group = { count.count, count.complete, Mc::is_sidewinder(station.weapon) };
		}
	}
	output.stores.ir_seeker = stores_data_.ir_seeker;
	output.stores.seeker_control = stores_data_.seeker_control;
	output.stores.selected_weapon = stores_data_.selected_weapon;
	output.control_inputs = input_output_data_.input.control_inputs;
	output.action_requests = external_actions_.pending();
	result.publish(AircraftDataKeys::kRadarRequests, radar_requests_.pending());
	result.publish(AircraftDataKeys::kCountermeasureRequests, countermeasure_control_.pending());
	result.publish(AircraftDataKeys::kMissionComputerSnapshot, output);
}

void MissionComputer::consume_commands()
{
	auto& pending = input_output_data_.input.pending_commands;
	while (!pending.empty())
	{
		const auto& intent = pending.front();
		record_control_input(intent.command);
		switch (intent.target)
		{
		case Mc::MissionCommandTarget::Mode:
		{
			const auto previous_mode = mode_data_.operating_mode();
			mode_management_.handle(intent.command);
			if (previous_mode != mode_data_.operating_mode())
			{
				held_tms_up_.source = SensorControlSource::None;
				held_tms_right_.source = SensorControlSource::None;
			}
			sensor_of_interest_.refresh();
			break;
		}
		case Mc::MissionCommandTarget::Countermeasure:
			countermeasure_control_.handle(intent.command);
			break;
		case Mc::MissionCommandTarget::SensorControl:
			route_sensor_control(intent.command);
			break;
		case Mc::MissionCommandTarget::FireControl:
			fire_control_.handle(intent.command, input_output_data_.input.observed_at);
			break;
		}
		stores_management_.dispatch();
		// sigslot 的同步回呼已全部返回，這時才結束本筆指令並移往下一筆。
		pending.pop_front();
	}
}
void MissionComputer::route_sensor_control(const Command& command)
{
	if (command.id == CommandId::PressDmsUp || command.id == CommandId::PressDmsDown)
	{
		sensor_of_interest_.handle(command);
		return;
	}
	const bool pressed = Common::command_value_is_pressed(command.value_normalized);
	SensorControlSource source = sensor_of_interest_data_.source;
	HeldSensorInput* held_input = nullptr;
	if (command.id == CommandId::SetTmsUp)
		held_input = &held_tms_up_;
	else if (command.id == CommandId::PressTmsRight)
		held_input = &held_tms_right_;
	if (held_input)
	{
		if (pressed)
		{
			if (!held_input->held)
				*held_input = { true, source };
			source = held_input->source;
		}
		else
		{
			// 放開沿用按下時的接收者，完成同一次操作的生命週期。
			source = held_input->source;
			*held_input = {};
		}
	}
	sensor_control_telemetry_.record_tms(command, source, fire_control_data_.targeting.last_tms_request);
	if (source == SensorControlSource::Radar)
		fire_control_.handle(command, input_output_data_.input.observed_at);
}

void MissionComputer::record_control_input(const Command& command)
{
	auto& input = input_output_data_.input;
	if (input.command_sequence == kMaximumExactCockpitInteger)
		throw std::overflow_error("MC input sequence exhausted its exact numeric range.");
	const auto sequence = ++input.command_sequence;
	auto& controls = input.control_inputs;
	const bool pressed = Common::command_value_is_pressed(command.value_normalized);
	if (command.id == CommandId::SetTriggerSecondStage)
		controls.trigger_second_stage_held = pressed;
	if (!pressed)
		return;
	switch (command.id)
	{
	case CommandId::SetMasterArmOn:
	case CommandId::SetMasterArmOff:
	case CommandId::SetMasterArmSim:
		controls.master_arm_press_sequence = sequence;
		break;
	case CommandId::SelectNavigationMode:
		controls.navigation_press_sequence = sequence;
		break;
	case CommandId::SelectDogfightMode:
		controls.dogfight_press_sequence = sequence;
		break;
	case CommandId::SelectMissileOverride:
		controls.missile_override_press_sequence = sequence;
		break;
	case CommandId::SetMissileUncage:
	case CommandId::ToggleMissileUncage:
		controls.missile_uncage_press_sequence = sequence;
		break;
	case CommandId::SetWeaponRelease:
		controls.weapon_release_press_sequence = sequence;
		break;
	default:
		break;
	}
}

}
