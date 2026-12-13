#include "MassPropertiesModel.h"

namespace
{
// 燃油質量差值的固定機體軸作用點（m）
constexpr double kFuelMassPositionX = -1.0;
constexpr double kFuelMassPositionY = 1.0;
constexpr double kFuelMassPositionZ = 0.0;
}

namespace Core
{
namespace Simulation
{
const MassDeltaResult& MassPropertiesModel::step(const FuelData& fuel)
{
	// 清除上次差值並檢查燃油消耗
	result_ = {};
	if (fuel.consumed_mass_kg <= 0.0)
	{
		return result_;
	}

	// 組合燃油質量差值及作用點
	result_.available = true;
	result_.delta.mass_kg = fuel.consumed_mass_kg;
	result_.delta.position_body_m = { kFuelMassPositionX, kFuelMassPositionY, kFuelMassPositionZ };
	return result_;
}
}
}
