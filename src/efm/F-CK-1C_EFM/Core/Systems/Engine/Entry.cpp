#include "Engine.h"

#include <utility>

namespace Core
{
namespace Systems
{
SystemEntry make_engine_system_entry(const EngineConfig& config)
{
	validate_engine_config(config);
	return { "engine",
		     [owned_config = config](const FlightSetupContext& setup)
		     {
		         return std::make_unique<Engine>(owned_config, setup.start_mode);
		     } };
}

namespace Catalog
{
namespace Engine
{
/// @brief 以本專案的預設引擎設定建立目錄項目。
SystemEntry create_entry()
{
	return make_engine_system_entry(fck1c_engine_config());
}
}
}
}
}
