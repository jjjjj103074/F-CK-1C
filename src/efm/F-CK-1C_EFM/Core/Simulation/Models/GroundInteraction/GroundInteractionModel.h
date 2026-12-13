#pragma once

#include "GroundInteractionConfig.h"
#include "../ModelEffect.h"
#include "../../AircraftState.h"
#include "../../../Contracts/AircraftData.h"
#include "../../../Contracts/FrameContracts.h"

#include <memory>
#include <vector>

namespace Core
{
namespace Simulation
{
struct GroundInteractionModelInput
{
	const EngineData& engines;
	const LandingGearData& landing_gear;
	const AircraftState& observation;
	const FrameDataAvailability& availability;
	double total_thrust_force_n = 0.0;
};

struct GroundInteractionResult
{
	std::vector<ModelEffect> effects;
	bool used_fallback = false;
};

class GroundInteractionModel final
{
public:
	/// @brief 驗證地面接觸設定並建立模型。
	explicit GroundInteractionModel(const GroundInteractionConfig& config);
	/// @brief 釋放地面交互模型狀態。
	~GroundInteractionModel();

	GroundInteractionModel(const GroundInteractionModel&) = delete;
	GroundInteractionModel& operator=(const GroundInteractionModel&) = delete;

	/// @brief 依接地、懸吊回饋與推進輸入計算地面補充效應，回傳內部結果參考。
	const GroundInteractionResult& step(const GroundInteractionModelInput& input);

private:
	struct Implementation;
	std::unique_ptr<Implementation> implementation_;
};
}
}
