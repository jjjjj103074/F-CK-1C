#include "PilotControls.h"

namespace Core
{
namespace Systems
{
namespace Catalog
{
namespace PilotControls
{
/// @brief 建立駕駛操縱的目錄項目，以飛行初始油門位置建立實例。
SystemEntry create_entry()
{
	return { "pilot_controls",
		     [](const FlightSetupContext& setup)
		     {
		         return std::make_unique<Core::Systems::PilotControls>(setup.initial_throttle_levers);
		     } };
}
}
}
}
}
