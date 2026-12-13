#include "AirframeStructure.h"

namespace Core
{
namespace Systems
{
namespace Catalog
{
namespace AirframeStructure
{
/// @brief 建立機身結構系統的目錄項目，供各次飛行產生獨立實例。
SystemEntry create_entry()
{
	return { "airframe_structure",
		     [](const FlightSetupContext&)
		     {
		         return std::make_unique<Core::Systems::AirframeStructure>();
		     } };
}
}
}
}
}
