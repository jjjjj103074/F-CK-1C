#pragma once

#include <functional>
#include <memory>

namespace Core
{
namespace Simulation
{
class AircraftSimulation;
struct FlightSetupContext;

/// @brief 依飛行初始配置建立並回傳模擬實例的工廠。
using AircraftSimulationFactory = std::function<std::unique_ptr<AircraftSimulation>(const FlightSetupContext&)>;
}
}
