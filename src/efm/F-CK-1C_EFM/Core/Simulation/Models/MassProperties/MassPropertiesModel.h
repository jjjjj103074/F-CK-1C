#pragma once

#include "../../../Contracts/AircraftData.h"
#include "../../../Contracts/FrameContracts.h"

namespace Core
{
namespace Simulation
{
class MassPropertiesModel final
{
public:
	/// @brief 以燃油消耗量建立質量差值並回傳結果參考，沒有消耗時標記無差值。
	const MassDeltaResult& step(const FuelData& fuel);

private:
	MassDeltaResult result_;
};
}
}
