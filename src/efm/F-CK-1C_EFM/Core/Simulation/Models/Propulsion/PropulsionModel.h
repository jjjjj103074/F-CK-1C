#pragma once

#include "PropulsionConfig.h"
#include "../ModelEffect.h"
#include "../../AircraftState.h"
#include "../../../Contracts/AircraftData.h"
#include "../../../Contracts/FrameContracts.h"

#include <vector>

namespace Core
{
namespace Simulation
{
struct PropulsionModelInput
{
	const EngineData& engines;
	const AircraftState& observation;
	const PropulsionTestIntent& diagnostics;
};

struct PropulsionResult
{
	std::vector<ModelEffect> effects;
	double left_thrust_force_n = 0.0;
	double right_thrust_force_n = 0.0;
};

class PropulsionModel final
{
public:
	/// @brief 驗證推進設定，初始化模型和推力效應緩衝區。
	explicit PropulsionModel(const PropulsionConfig& config);

	/// @brief 依引擎、飛行觀測及推進測試資料產生推力，回傳內部結果參考。
	const PropulsionResult& step(const PropulsionModelInput& input);

private:
	const PropulsionConfig config_;
	PropulsionResult result_;
};
}
}
