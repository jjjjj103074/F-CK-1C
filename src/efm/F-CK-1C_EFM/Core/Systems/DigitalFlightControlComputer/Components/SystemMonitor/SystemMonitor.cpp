#include "SystemMonitor.h"

#include "../../Database/InputOutputData.h"
#include "../../Database/SystemStatusTables.h"

namespace Core::Systems::Dflcc
{
SystemMonitor::SystemMonitor(const InputOutputData& input_output, SystemStatusTables& system_status)
    : input_output_(input_output),
      system_status_(system_status)
{
}

void SystemMonitor::step(std::chrono::nanoseconds scheduled_time, double dt_s)
{
	(void)scheduled_time;
	(void)dt_s;
}
}
