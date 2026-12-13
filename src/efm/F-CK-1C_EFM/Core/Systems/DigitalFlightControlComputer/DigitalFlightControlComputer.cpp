#include "DigitalFlightControlComputer.h"

#include "../SystemPipeline.h"
#include "../SystemUpdateRates.h"

namespace Core::Systems
{
DigitalFlightControlComputer::DigitalFlightControlComputer()
    : amux_processor_(amux_data_),
      system_monitor_(input_output_data_, system_status_tables_),
      selector_monitor_(input_output_data_, system_status_tables_),
      failure_manager_(system_status_tables_),
      control_laws_(input_output_data_, control_law_data_, system_status_tables_),
      executive_(executive_tables_,
                 amux_processor_,
                 system_monitor_,
                 selector_monitor_,
                 failure_manager_,
                 control_laws_),
      startup_and_restart_(executive_)
{
	startup_and_restart_.start();
}

void DigitalFlightControlComputer::set_powered(bool powered) noexcept
{
	powered_ = powered;
}

bool DigitalFlightControlComputer::powered() const noexcept
{
	return powered_;
}

void DigitalFlightControlComputer::setup(SystemSetup& setup)
{
	// 登記 Pipeline 呼叫此系統的頻率
	setup.update_rate_hz(kF16XlDflcsReferenceUpdateRateHz);

	// 宣告飛控輸入依賴
	setup.read(AircraftDataKeys::kFlightControlObservation);
	setup.read(AircraftDataKeys::kPilotControlSignal);
	setup.read(AircraftDataKeys::kLandingGearData);
	setup.read(AircraftDataKeys::kFlightControlActuatorState);

	// 宣告舵面需求與狀態快照的初值
	setup.publish(AircraftDataKeys::kFlightControlActuatorCommand, input_output_data_.output.actuator_command);
	setup.publish(AircraftDataKeys::kAutomaticFlightControlSnapshot, system_status_tables_.automatic_flight_control);
	setup.publish(AircraftDataKeys::kDigitalFlightControlComputerSnapshot,
	              system_status_tables_.digital_flight_control_computer);
}

void DigitalFlightControlComputer::step(const SystemStepContext& context,
                                        const AircraftDataView& aircraft,
                                        SystemResult& result)
{
	if (!powered_)
	{
		// 跳過更新，由 Pipeline 保留已發布的輸出
		return;
	}

	// 擷取飛控輸入快照
	read_inputs(aircraft);

	// 使用同一份輸入快照補跑所有到期任務
	executive_.step(context.scheduled_time);

	// 發布舵面需求與狀態快照
	publish_outputs(result);
}

void DigitalFlightControlComputer::read_inputs(const AircraftDataView& aircraft)
{
	input_output_data_.input = { aircraft.read(AircraftDataKeys::kFlightControlObservation),
		                         aircraft.read(AircraftDataKeys::kPilotControlSignal),
		                         aircraft.read(AircraftDataKeys::kLandingGearData),
		                         aircraft.read(AircraftDataKeys::kFlightControlActuatorState) };
}

void DigitalFlightControlComputer::publish_outputs(SystemResult& result) const
{
	result.publish(AircraftDataKeys::kFlightControlActuatorCommand, input_output_data_.output.actuator_command);
	result.publish(AircraftDataKeys::kAutomaticFlightControlSnapshot, system_status_tables_.automatic_flight_control);
	result.publish(AircraftDataKeys::kDigitalFlightControlComputerSnapshot,
	               system_status_tables_.digital_flight_control_computer);
}
}
