#pragma once

#include "AircraftState.h"
#include "../Contracts/FrameContracts.h"

#include <array>
#include <memory>

namespace Core
{
namespace Systems
{
class AircraftDataSnapshot;
}

namespace Simulation
{
class AerodynamicsModel;
class GroundInteractionModel;
class MassPropertiesModel;
class PropulsionModel;

struct SimulationModels
{
	/// @brief 建立尚未配置模型的所有權集合。
	SimulationModels();
	/// @brief 釋放本集合擁有的模型。
	~SimulationModels();
	/// @brief 移轉來源集合的模型所有權。
	SimulationModels(SimulationModels&&) noexcept;
	/// @brief 接管來源集合的模型，回傳此集合參考。
	SimulationModels& operator=(SimulationModels&&) noexcept;

	SimulationModels(const SimulationModels&) = delete;
	SimulationModels& operator=(const SimulationModels&) = delete;

	std::unique_ptr<AerodynamicsModel> aerodynamics;
	std::unique_ptr<PropulsionModel> propulsion;
	std::unique_ptr<GroundInteractionModel> ground_interaction;
	std::unique_ptr<MassPropertiesModel> mass_properties;
};

struct SimulationFrameInput
{
	const Systems::AircraftDataSnapshot& aircraft;
	const AircraftState& observation;
	const FrameInput& frame;
	bool easy_flight = false;
};

struct SimulationResult
{
	ForceMomentOutput force_moment;
	std::array<double, kFrameEngineCount> thrust_force_n = {};
	MassDeltaResult mass_effect;
	double shake_amplitude_normalized = 0.0;
};

class SimulationPipeline final
{
public:
	/// @brief 接管氣動力、推進、地面與質量模型以建立模擬流程。
	explicit SimulationPipeline(SimulationModels models);
	/// @brief 釋放模擬模型與流程結果。
	~SimulationPipeline();

	SimulationPipeline(const SimulationPipeline&) = delete;
	SimulationPipeline& operator=(const SimulationPipeline&) = delete;

	/// @brief 以系統快照與飛行輸入計算一幀模型結果，回傳內部結果參考。
	const SimulationResult& step(const SimulationFrameInput& input);
	/// @brief 回傳目前模型結果的唯讀參考。
	const SimulationResult& result() const;

private:
	struct Implementation;
	std::unique_ptr<Implementation> implementation_;
};
}
}
