#include "SimulationPipeline.h"

#include "ForceMoment.h"
#include "Models/ModelExecutionContext.h"
#include "../Systems/SystemPipeline.h"
#include "Models/Aerodynamics/AerodynamicsModel.h"
#include "Models/GroundInteraction/GroundInteractionModel.h"
#include "Models/MassProperties/MassPropertiesModel.h"
#include "Models/Propulsion/PropulsionModel.h"

#include <stdexcept>
#include <utility>
#include <vector>

namespace Core
{
namespace Simulation
{
SimulationModels::SimulationModels() = default;
SimulationModels::~SimulationModels() = default;
SimulationModels::SimulationModels(SimulationModels&&) noexcept = default;
SimulationModels& SimulationModels::operator=(SimulationModels&&) noexcept = default;

namespace
{
class FrameAccumulator final
{
public:
	/// @brief 以指定機體軸質心建立合力與合力矩累加器。
	explicit FrameAccumulator(const Common::Vec3& center_of_mass)
	{
		output_.center_of_mass_body_m = center_of_mass;
	}

	/// @brief 將指定效應序列的力與力矩加入累加器。
	void apply(const std::vector<ModelEffect>& effects)
	{
		// 依序累加力與力矩
		for (const ModelEffect& effect : effects)
		{
			if (effect.type == ModelEffectType::LocalForce)
			{
				Core::add_local_force(
				    output_.force_body_n,
				    output_.moment_body_nm,
				    { output_.center_of_mass_body_m, effect.force_body_n, effect.application_position_body_m });
				continue;
			}
			Core::add_local_moment(output_.moment_body_nm, effect.moment_body_nm);
		}
	}

	/// @brief 回傳合力、合力矩與質心輸出的唯讀參考。
	const ForceMomentOutput& output() const
	{
		return output_;
	}

private:
	ForceMomentOutput output_;
};
}

struct SimulationPipeline::Implementation
{
	/// @brief 接管輸入的模型集合並確認四個模型皆存在。
	explicit Implementation(SimulationModels models)
	    : aerodynamics(std::move(models.aerodynamics)),
	      propulsion(std::move(models.propulsion)),
	      ground_interaction(std::move(models.ground_interaction)),
	      mass_properties(std::move(models.mass_properties))
	{
		if (!aerodynamics || !propulsion || !ground_interaction || !mass_properties)
		{
			throw std::invalid_argument("SimulationPipeline requires every simulation model.");
		}
	}

	/// @brief 從幀輸入組合氣動模型需要的飛機、舵面、起落架與機身資料。
	AerodynamicsModelInput make_aerodynamics_input(const SimulationFrameInput& input) const;
	/// @brief 從幀輸入組合引擎、飛機與推進測試資料。
	PropulsionModelInput make_propulsion_input(const SimulationFrameInput& input) const;
	/// @brief 由幀輸入與左右引擎推力結果組合地面交互模型輸入。
	GroundInteractionModelInput make_ground_input(const SimulationFrameInput& input,
	                                              const PropulsionResult& propulsion_result) const;
	/// @brief 由幀輸入執行氣動模型並回傳其結果參考。
	const AerodynamicsResult& step_aerodynamics(const SimulationFrameInput& input);
	/// @brief 由幀輸入執行推進模型並回傳其結果參考。
	const PropulsionResult& step_propulsion(const SimulationFrameInput& input);
	/// @brief 由幀輸入與推進結果執行地面交互模型並回傳其結果參考。
	const GroundInteractionResult& step_ground_interaction(const SimulationFrameInput& input,
	                                                       const PropulsionResult& propulsion_result);
	/// @brief 依幀輸入中的燃油資料執行質量模型並回傳差值結果參考。
	const MassDeltaResult& step_mass_properties(const SimulationFrameInput& input);
	/// @brief 執行本幀模型、按固定順序累加效應，回傳內部模擬結果參考。
	const SimulationResult& step(const SimulationFrameInput& input);

	std::unique_ptr<AerodynamicsModel> aerodynamics;
	std::unique_ptr<PropulsionModel> propulsion;
	std::unique_ptr<GroundInteractionModel> ground_interaction;
	std::unique_ptr<MassPropertiesModel> mass_properties;
	SimulationResult current_result;
};

AerodynamicsModelInput SimulationPipeline::Implementation::make_aerodynamics_input(
    const SimulationFrameInput& input) const
{
	return { input.aircraft.read(AircraftDataKeys::kFlightControlActuatorState),
		     input.aircraft.read(AircraftDataKeys::kSecondaryControlPosition),
		     input.aircraft.read(AircraftDataKeys::kLandingGearData),
		     input.aircraft.read(AircraftDataKeys::kAirframeIntegrity),
		     input.observation,
		     input.easy_flight };
}

PropulsionModelInput SimulationPipeline::Implementation::make_propulsion_input(const SimulationFrameInput& input) const
{
	return { input.aircraft.read(AircraftDataKeys::kEngineData),
		     input.observation,
		     input.aircraft.read(AircraftDataKeys::kPropulsionTestIntent) };
}

GroundInteractionModelInput SimulationPipeline::Implementation::make_ground_input(
    const SimulationFrameInput& input,
    const PropulsionResult& propulsion_result) const
{
	return { input.aircraft.read(AircraftDataKeys::kEngineData),
		     input.aircraft.read(AircraftDataKeys::kLandingGearData),
		     input.observation,
		     input.frame.availability,
		     propulsion_result.left_thrust_force_n + propulsion_result.right_thrust_force_n };
}

const AerodynamicsResult& SimulationPipeline::Implementation::step_aerodynamics(const SimulationFrameInput& input)
{
	return Detail::invoke_model_action(Detail::kAerodynamicsOwner,
	                                   Detail::kModelStepOperation,
	                                   [this, &input]() -> const AerodynamicsResult&
	                                   {
		                                   return aerodynamics->step(make_aerodynamics_input(input));
	                                   });
}

const PropulsionResult& SimulationPipeline::Implementation::step_propulsion(const SimulationFrameInput& input)
{
	return Detail::invoke_model_action(Detail::kPropulsionOwner,
	                                   Detail::kModelStepOperation,
	                                   [this, &input]() -> const PropulsionResult&
	                                   {
		                                   return propulsion->step(make_propulsion_input(input));
	                                   });
}

const GroundInteractionResult& SimulationPipeline::Implementation::step_ground_interaction(
    const SimulationFrameInput& input,
    const PropulsionResult& propulsion_result)
{
	return Detail::invoke_model_action(Detail::kGroundInteractionOwner,
	                                   Detail::kModelStepOperation,
	                                   [this, &input, &propulsion_result]() -> const GroundInteractionResult&
	                                   {
		                                   return ground_interaction->step(make_ground_input(input, propulsion_result));
	                                   });
}

const MassDeltaResult& SimulationPipeline::Implementation::step_mass_properties(const SimulationFrameInput& input)
{
	return Detail::invoke_model_action(Detail::kMassPropertiesOwner,
	                                   Detail::kModelStepOperation,
	                                   [this, &input]() -> const MassDeltaResult&
	                                   {
		                                   return mass_properties->step(
		                                       input.aircraft.read(AircraftDataKeys::kFuelData));
	                                   });
}

const SimulationResult& SimulationPipeline::Implementation::step(const SimulationFrameInput& input)
{
	// 執行氣動、推進、地面交互與質量模型
	const AerodynamicsResult& aerodynamics_result = step_aerodynamics(input);
	const PropulsionResult& propulsion_result = step_propulsion(input);
	const GroundInteractionResult& ground_result = step_ground_interaction(input, propulsion_result);
	const MassDeltaResult& mass_result = step_mass_properties(input);

	// 固定效應累加順序，使浮點結果一致
	FrameAccumulator accumulator(input.observation.center_of_mass_body_m);
	accumulator.apply(aerodynamics_result.primary_effects);
	accumulator.apply(propulsion_result.effects);
	accumulator.apply(aerodynamics_result.supplemental_effects);
	accumulator.apply(ground_result.effects);

	// 組合本幀模擬結果
	current_result.force_moment = accumulator.output();
	current_result.thrust_force_n = { propulsion_result.left_thrust_force_n, propulsion_result.right_thrust_force_n };
	current_result.mass_effect = mass_result;
	current_result.shake_amplitude_normalized = aerodynamics_result.shake_amplitude_normalized;
	return current_result;
}

SimulationPipeline::SimulationPipeline(SimulationModels models)
    : implementation_(std::make_unique<Implementation>(std::move(models)))
{
}

SimulationPipeline::~SimulationPipeline() = default;

const SimulationResult& SimulationPipeline::step(const SimulationFrameInput& input)
{
	return implementation_->step(input);
}

const SimulationResult& SimulationPipeline::result() const
{
	return implementation_->current_result;
}
}
}
