#include "DebugIndicatorCommandHandler.h"

#include "../BridgeContext.h"
#include "../../../DcsIds/CustomCommands.g.h"

#include <cmath>

namespace DcsBridge
{
namespace Internal
{
bool handle_debug_indicator_command(BridgeContext& context, int command, float value)
{
	if (command != DcsIds::Commands::DebugIndicatorToggle)
	{
		return false;
	}

	// 飛行可用且命令值為正時切換除錯顯示
	CockpitParameterEvents events;
	(void)context.perform_flight_action(
	    { "ed_fm_set_command", "command", command },
	    [&context, &events, value]()
	    {
		    if (!std::isfinite(value))
		    {
			    context.event_reporter().log_invalid_numeric("ed_fm_set_command", "value", value);
			    return;
		    }
		    if (value > 0.0F)
		    {
			    events = context.debug_indicator_exporter().toggle();
		    }
	    });

	// 回報座艙參數的寫入事件
	context.event_reporter().log_cockpit_parameter_events(events);
	return true;
}
}
}
