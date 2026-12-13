#include "SecondaryFlightControls.h"

#include "Common/CommandValue.h"
#include "../SystemPipeline.h"
#include "../SystemUpdateRates.h"

namespace Core
{
namespace Systems
{
SecondaryFlightControls::SecondaryFlightControls(StartMode start_mode)
{
	// 為熱地面起始設定放下的襟翼及縫翼
	if (start_mode == StartMode::HotGround)
	{
		::Systems::configure_hot_ground_start_devices(devices_);
	}

	// 彙整初始舵面位置
	refresh_position();
}

void SecondaryFlightControls::setup(SystemSetup& setup)
{
	// 登錄次要舵面的定期輸入與輸出
	setup.update_rate_hz(kProjectDefinedFallbackUpdateRateHz);
	setup.read(AircraftDataKeys::kAircraftObservation);
	setup.read(AircraftDataKeys::kLandingGearData);
	setup.publish(AircraftDataKeys::kSecondaryControlPosition, position_);

	// 登錄空氣煞車與襟翼操作
	register_commands(setup);
}

void SecondaryFlightControls::register_commands(SystemSetup& setup)
{
	const CommandId commands[] = { CommandId::ToggleAirbrake, CommandId::SetAirbrake,  CommandId::ToggleFlaps,
		                           CommandId::SetFlapsUp,     CommandId::SetFlapsAuto, CommandId::SetFlapsDown };
	for (CommandId id : commands)
	{
		setup.register_command_handler(id,
		                               [this](const SystemActionContext&, const Command& command)
		                               {
			                               handle_command(command);
		                               });
	}
}

void SecondaryFlightControls::step(const SystemStepContext& context,
                                   const AircraftDataView& aircraft,
                                   SystemResult& result)
{
	(void)context;

	// 讀取真空速及起落架位置
	const AircraftObservation& observation = aircraft.read(AircraftDataKeys::kAircraftObservation);
	const double gear = aircraft.read(AircraftDataKeys::kLandingGearData).position_normalized;

	// 更新並發布次要舵面位置
	result.publish(AircraftDataKeys::kSecondaryControlPosition, step(observation.true_airspeed_mps, gear));
}

const SecondaryControlPosition& SecondaryFlightControls::step(double true_airspeed_mps, double gear_position_normalized)
{
	::Systems::update_airframe_device_positions(devices_, { true_airspeed_mps, gear_position_normalized });
	refresh_position();
	return position_;
}

void SecondaryFlightControls::handle_command(const Command& command)
{
	switch (command.id)
	{
	case CommandId::ToggleAirbrake:
		::Systems::toggle_airbrake(devices_);
		break;
	case CommandId::SetAirbrake:
		::Systems::set_airbrake(devices_, Common::command_value_is_pressed(command.value_normalized));
		break;
	case CommandId::ToggleFlaps:
		::Systems::toggle_flap_mode(devices_);
		break;
	case CommandId::SetFlapsUp:
		::Systems::set_flap_mode(devices_, ::Systems::FLAP_MODE_UP);
		break;
	case CommandId::SetFlapsAuto:
		::Systems::set_flap_mode(devices_, ::Systems::FLAP_MODE_AUTO);
		break;
	case CommandId::SetFlapsDown:
		::Systems::set_flap_mode(devices_, ::Systems::FLAP_MODE_DOWN);
		break;
	default:
		break;
	}
}

void SecondaryFlightControls::refresh_position()
{
	position_ = { devices_.flaps_position_normalized,
		          devices_.slats_position_normalized,
		          devices_.airbrake_position_normalized };
}

const SecondaryControlPosition& SecondaryFlightControls::position() const
{
	return position_;
}
}
}
