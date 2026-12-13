#include "DigitalFlightControlComputer.h"

namespace Core::Systems::Catalog::DigitalFlightControlComputer
{
/// @brief 建立 DFLCC 的系統目錄項目，包含識別碼與每次飛行建立實例的工廠。
SystemEntry create_entry()
{
	SystemEntry entry;

	entry.id = "digital_flight_control_computer";
	entry.factory = [](const FlightSetupContext&)
	{
		return std::make_unique<Core::Systems::DigitalFlightControlComputer>();
	};
	return entry;
}
}
