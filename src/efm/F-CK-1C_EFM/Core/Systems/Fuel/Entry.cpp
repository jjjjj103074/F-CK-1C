#include "Fuel.h"

namespace Core
{
namespace Systems
{
namespace Catalog
{
namespace Fuel
{
/// @brief 建立燃油系統的目錄項目，以飛行初始油量建立實例。
SystemEntry create_entry()
{
	return { "fuel",
		     [](const FlightSetupContext& setup)
		     {
		         return std::make_unique<Core::Systems::Fuel>(setup.fuel);
		     } };
}
}
}
}
}
