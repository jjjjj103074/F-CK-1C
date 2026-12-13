#include "SelectorMonitor.h"

#include "../../Database/InputOutputData.h"
#include "../../Database/SystemStatusTables.h"

namespace Core::Systems::Dflcc
{
SelectorMonitor::SelectorMonitor(const InputOutputData& input_output, SystemStatusTables& system_status)
    : input_output_(input_output),
      system_status_(system_status)
{
}

void SelectorMonitor::step(std::chrono::nanoseconds scheduled_time, double dt_s)
{
	(void)scheduled_time;
	(void)dt_s;
}
}
