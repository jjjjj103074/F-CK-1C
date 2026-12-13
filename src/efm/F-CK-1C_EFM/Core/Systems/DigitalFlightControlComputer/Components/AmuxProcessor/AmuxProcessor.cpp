#include "AmuxProcessor.h"

#include "../../Database/AmuxData.h"

namespace Core::Systems::Dflcc
{
AmuxProcessor::AmuxProcessor(AmuxData& amux)
    : amux_(amux)
{
}

void AmuxProcessor::step(std::chrono::nanoseconds scheduled_time, double dt_s)
{
	(void)scheduled_time;
	(void)dt_s;
}
}
