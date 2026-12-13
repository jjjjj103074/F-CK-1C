#include "PropulsionDiagnostics.h"

#include <memory>

namespace Core
{
namespace Systems
{
namespace Catalog
{
namespace PropulsionDiagnostics
{
/// @brief 建立推進診斷系統的目錄項目，供各次飛行產生獨立實例。
SystemEntry create_entry()
{
	return { "propulsion_diagnostics",
		     [](const FlightSetupContext&)
		     {
		         return std::make_unique<Core::Systems::PropulsionDiagnostics>();
		     } };
}
}
}
}
}
