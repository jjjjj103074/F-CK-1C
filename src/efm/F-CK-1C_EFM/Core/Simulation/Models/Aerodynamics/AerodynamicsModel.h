#pragma once

#include "AerodynamicsConfig.h"
#include "../ModelEffect.h"
#include "../../AircraftState.h"
#include "../../../Contracts/AircraftData.h"

#include <memory>
#include <vector>

namespace Core
{
namespace Simulation
{
struct AerodynamicsModelInput
{
	const FlightControlActuatorState& primary;
	const SecondaryControlPosition& secondary;
	const LandingGearData& landing_gear;
	const AirframeIntegrity& integrity;
	const AircraftState& observation;
	bool easy_flight = false;
};

struct AerodynamicsResult
{
	std::vector<ModelEffect> primary_effects;
	std::vector<ModelEffect> supplemental_effects;
	double shake_amplitude_normalized = 0.0;
};

class AerodynamicsModel final
{
public:
	/// @brief 驗證氣動設定並配置各類效應的內部儲存空間。
	explicit AerodynamicsModel(const AerodynamicsConfig& config);
	/// @brief 釋放氣動模型狀態。
	~AerodynamicsModel();

	AerodynamicsModel(const AerodynamicsModel&) = delete;
	AerodynamicsModel& operator=(const AerodynamicsModel&) = delete;

	/// @brief 依舵面、飛行狀態及機身完整度計算氣動效應與震動，回傳內部結果參考。
	const AerodynamicsResult& step(const AerodynamicsModelInput& input);

private:
	struct Implementation;
	std::unique_ptr<Implementation> implementation_;
};
}
}
