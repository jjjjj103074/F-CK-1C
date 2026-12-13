#pragma once

#include "../../../Contracts/CockpitContracts.h"

namespace Core::Systems::Dflcc
{
/// @brief DFLCC 共用的狀態快照分區，兩種快照均維持初始的不可用狀態。
struct SystemStatusTables
{
	DigitalFlightControlComputerSnapshot digital_flight_control_computer;
	AutomaticFlightControlSnapshot automatic_flight_control;
};
}
