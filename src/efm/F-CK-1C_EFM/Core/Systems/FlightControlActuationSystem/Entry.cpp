#include "FlightControlActuationSystem.h"

namespace Core
{
namespace Systems
{
namespace Catalog
{
namespace FlightControlActuationSystem
{
/// @brief 以本專案的預設設定建立飛控致動系統的目錄項目。
SystemEntry create_entry()
{
	return make_flight_control_actuation_system_entry(fck1c_flight_control_actuation_system_config());
}
}
}
}
}
