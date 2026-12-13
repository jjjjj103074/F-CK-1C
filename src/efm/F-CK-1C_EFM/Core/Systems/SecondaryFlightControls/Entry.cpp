#include "SecondaryFlightControls.h"

namespace Core
{
namespace Systems
{
namespace Catalog
{
namespace SecondaryFlightControls
{
/// @brief 建立次要飛控的目錄項目，依起始模式初始化實例。
SystemEntry create_entry()
{
	return { "secondary_flight_controls",
		     [](const FlightSetupContext& setup)
		     {
		         return std::make_unique<Core::Systems::SecondaryFlightControls>(setup.start_mode);
		     } };
}
}
}
}
}
