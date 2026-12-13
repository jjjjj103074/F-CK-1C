#include "DcsCommandRouter.h"

#include "../../DcsIds/Commands.h"

#include <cmath>
#include <cstddef>
#include <iterator>

namespace
{
constexpr double kPitchTrimStep = 0.0015;
constexpr double kRollTrimStep = 0.001;
constexpr double kYawTrimStep = 0.001;
constexpr double kThrottleStep = 0.0075;

enum class ValueRule
{
	PassThrough,
	Negate,
	Constant,
	PressOnly
};

struct CommandBinding
{
	int dcs_id;
	Core::CommandId command_id;
	ValueRule value_rule;
	double constant;
};

#define BIND_INPUT(id, action) { DcsIds::Commands::id, Core::CommandId::action, ValueRule::PassThrough, 0.0 }
#define BIND_NEGATED_INPUT(id, action) { DcsIds::Commands::id, Core::CommandId::action, ValueRule::Negate, 0.0 }
#define BIND_CONST(id, action, value) { DcsIds::Commands::id, Core::CommandId::action, ValueRule::Constant, value }
#define BIND_PRESS(id, action) { DcsIds::Commands::id, Core::CommandId::action, ValueRule::PressOnly, 0.0 }

// DCS 命令、核心操作及取值規則的對照表
constexpr CommandBinding kBindings[] = { BIND_INPUT(JoystickPitch, SetPitchAxis),
	                                     BIND_CONST(PitchUp, SetPitchDiscrete, 1.0),
	                                     BIND_CONST(PitchUpStop, SetPitchDiscrete, 0.0),
	                                     BIND_CONST(PitchDown, SetPitchDiscrete, -1.0),
	                                     BIND_CONST(PitchDownStop, SetPitchDiscrete, 0.0),
	                                     BIND_CONST(TrimUp, AdjustPitchTrim, kPitchTrimStep),
	                                     BIND_CONST(TrimDown, AdjustPitchTrim, -kPitchTrimStep),
	                                     BIND_INPUT(JoystickRoll, SetRollAxis),
	                                     BIND_CONST(RollLeft, SetRollDiscrete, -1.0),
	                                     BIND_CONST(RollLeftStop, SetRollDiscrete, 0.0),
	                                     BIND_CONST(RollRight, SetRollDiscrete, 1.0),
	                                     BIND_CONST(RollRightStop, SetRollDiscrete, 0.0),
	                                     BIND_CONST(TrimLeft, AdjustRollTrim, -kRollTrimStep),
	                                     BIND_CONST(TrimRight, AdjustRollTrim, kRollTrimStep),
	                                     BIND_NEGATED_INPUT(PedalYaw, SetYawAxis),
	                                     BIND_CONST(RudderLeft, SetYawDiscrete, 1.0),
	                                     BIND_CONST(RudderLeftStop, SetYawDiscrete, 0.0),
	                                     BIND_CONST(RudderRight, SetYawDiscrete, -1.0),
	                                     BIND_CONST(RudderRightStop, SetYawDiscrete, 0.0),
	                                     BIND_CONST(RudderTrimLeft, AdjustYawTrim, kYawTrimStep),
	                                     BIND_CONST(RudderTrimRight, AdjustYawTrim, -kYawTrimStep),
	                                     BIND_CONST(ResetTrim, ResetTrim, 0.0),
	                                     BIND_PRESS(FBWCatToggle, ToggleFbwCat),
	                                     BIND_PRESS(FBWCat1, SetFbwCat1),
	                                     BIND_PRESS(FBWCat3, SetFbwCat3),
	                                     BIND_PRESS(FBWGLimiterOverride, SetGLimiterOverride),
	                                     BIND_PRESS(FBWGLimiterOverrideToggle, ToggleGLimiterOverride),
	                                     BIND_CONST(EnginesOn, SetBothEngines, 1.0),
	                                     BIND_CONST(LeftEngineOn, SetLeftEngine, 1.0),
	                                     BIND_CONST(RightEngineOn, SetRightEngine, 1.0),
	                                     BIND_CONST(EnginesOff, SetBothEngines, 0.0),
	                                     BIND_CONST(LeftEngineOff, SetLeftEngine, 0.0),
	                                     BIND_CONST(RightEngineOff, SetRightEngine, 0.0),
	                                     BIND_INPUT(ThrottleAxis, SetCommonThrottleAxis),
	                                     BIND_INPUT(ThrottleAxisLeft, SetLeftThrottleAxis),
	                                     BIND_INPUT(ThrottleAxisRight, SetRightThrottleAxis),
	                                     BIND_CONST(ThrottleIncrease, StepCommonThrottle, kThrottleStep),
	                                     BIND_CONST(ThrottleLeftUp, StepLeftThrottle, kThrottleStep),
	                                     BIND_CONST(ThrottleRightUp, StepRightThrottle, kThrottleStep),
	                                     BIND_CONST(ThrottleDecrease, StepCommonThrottle, -kThrottleStep),
	                                     BIND_CONST(ThrottleLeftDown, StepLeftThrottle, -kThrottleStep),
	                                     BIND_CONST(ThrottleRightDown, StepRightThrottle, -kThrottleStep),
	                                     BIND_CONST(ThrottleStop, NoOp, 0.0),
	                                     BIND_CONST(AirBrakes, ToggleAirbrake, 0.0),
	                                     BIND_CONST(AirBrakesOff, SetAirbrake, 0.0),
	                                     BIND_CONST(AirBrakesOn, SetAirbrake, 1.0),
	                                     BIND_CONST(AirBrakesAuto, NoOp, 0.0),
	                                     BIND_CONST(AirBrakesUp, SetAirbrake, 0.0),
	                                     BIND_CONST(AirBrakesDown, SetAirbrake, 1.0),
	                                     BIND_CONST(FlapsToggle, ToggleFlaps, 0.0),
	                                     BIND_CONST(FlapsDown, SetFlapsDown, 0.0),
	                                     BIND_CONST(FlapsUp, SetFlapsUp, 0.0),
	                                     BIND_CONST(FlapsAuto, SetFlapsAuto, 0.0),
	                                     BIND_CONST(FlapsUpCmd, SetFlapsUp, 0.0),
	                                     BIND_CONST(FlapsDownCmd, SetFlapsDown, 0.0),
	                                     BIND_CONST(GearToggle, ToggleGear, 0.0),
	                                     BIND_CONST(GearDown, SetGear, 1.0),
	                                     BIND_CONST(GearUp, SetGear, 0.0),
	                                     BIND_CONST(GearAuto, NoOp, 0.0),
	                                     BIND_CONST(GearHandleUp, SetGear, 0.0),
	                                     BIND_CONST(GearHandleDown, SetGear, 1.0),
	                                     BIND_PRESS(NoseTurnToggle, ToggleNoseWheelSteering),
	                                     BIND_CONST(NoseTurnUp, SetNoseWheelSteering, 0.0),
	                                     BIND_CONST(NoseTurnAuto, SetNoseWheelSteering, 0.0),
	                                     BIND_CONST(NoseTurnDown, SetNoseWheelSteering, 1.0),
	                                     BIND_INPUT(WheelBrakeAxis, SetBrake),
	                                     BIND_INPUT(WheelBrakeAxisLeft, SetLeftBrake),
	                                     BIND_INPUT(WheelBrakeAxisRight, SetRightBrake),
	                                     BIND_CONST(WheelBrakeOn, SetBrake, 1.0),
	                                     BIND_CONST(WheelBrakeOff, SetBrake, 0.0),
	                                     BIND_CONST(WheelBrakeLeftOn, SetLeftBrake, 1.0),
	                                     BIND_CONST(WheelBrakeLeftOff, SetLeftBrake, 0.0),
	                                     BIND_CONST(WheelBrakeRightOn, SetRightBrake, 1.0),
	                                     BIND_CONST(WheelBrakeRightOff, SetRightBrake, 0.0),
	                                     BIND_INPUT(TriggerFirstStage, SetTriggerFirstStage),
	                                     BIND_PRESS(CMSForward, StartCmsForward),
	                                     BIND_PRESS(CMSAft, StartCmsAft),
	                                     BIND_PRESS(CMSLeft, StartCmsLeft),
	                                     BIND_PRESS(CMSRight, StartCmsRight),
	                                     BIND_PRESS(CMSPress, PressCms),
	                                     BIND_INPUT(TriggerSecondStage, SetTriggerSecondStage),
	                                     BIND_PRESS(MasterArmOn, SetMasterArmOn),
	                                     BIND_PRESS(MasterArmOff, SetMasterArmOff),
	                                     BIND_PRESS(MasterArmSim, SetMasterArmSim),
	                                     BIND_PRESS(DogfightSwitch, SelectDogfightMode),
	                                     BIND_INPUT(MissileUncage, SetMissileUncage),
	                                     BIND_INPUT(WeaponRelease, SetWeaponRelease),
	                                     BIND_INPUT(TMSUp, SetTmsUp),
	                                     BIND_PRESS(TMSDown, PressTmsDown),
	                                     BIND_PRESS(TMSLeft, PressTmsLeft),
	                                     BIND_PRESS(TMSRight, PressTmsRight),
	                                     BIND_PRESS(NavMode, SelectNavigationMode),
	                                     BIND_PRESS(MissileOverride, SelectMissileOverride),
	                                     BIND_PRESS(APMasterOn, EngageAutopilot),
	                                     BIND_PRESS(APMasterOff, DisengageAutopilot),
	                                     BIND_INPUT(APBypass, SetAutopilotBypass),
	                                     BIND_PRESS(APPitchAttitudeHold, SelectAutopilotPitchAttitudeHold),
	                                     BIND_PRESS(APPitchAltitudeHold, SelectAutopilotAltitudeHold),
	                                     BIND_PRESS(APRollAttitudeHold, SelectAutopilotRollAttitudeHold),
	                                     BIND_PRESS(APRollHeadingSelect, SelectAutopilotHeadingSelect),
	                                     BIND_PRESS(APHeadingSetIncrease, IncreaseAutopilotHeadingSelect),
	                                     BIND_PRESS(APHeadingSetDecrease, DecreaseAutopilotHeadingSelect),
	                                     BIND_PRESS(APAutoThrottleToggle, ToggleAutoThrottle),
	                                     BIND_PRESS(APAutoThrottleOn, EngageAutoThrottle),
	                                     BIND_PRESS(APAutoThrottleOff, DisengageAutoThrottle),
	                                     BIND_PRESS(APSpeedIncrease, IncreaseAutopilotSpeed),
	                                     BIND_PRESS(APSpeedDecrease, DecreaseAutopilotSpeed),
	                                     BIND_PRESS(EngineThrustCutTestToggle, ToggleThrustCutTest),
	                                     BIND_PRESS(EngineThrustCutTestEnable, EnableThrustCutTest),
	                                     BIND_PRESS(EngineThrustCutTestDisable, DisableThrustCutTest) };

#undef BIND_INPUT
#undef BIND_NEGATED_INPUT
#undef BIND_CONST
#undef BIND_PRESS

/// @brief 依繫結的取值規則轉換 DCS 輸入並回傳核心命令的值。
double mapped_value(const CommandBinding& binding, float input)
{
	switch (binding.value_rule)
	{
	case ValueRule::PassThrough:
		return input;
	case ValueRule::Negate:
		return -input;
	case ValueRule::PressOnly:
		return 1.0;
	case ValueRule::Constant:
		return binding.constant;
	}
	return 0.0;
}

/// @brief 判斷取值規則是否已知，使用常數時另外檢查有限性。
bool has_valid_rule(const CommandBinding& binding)
{
	switch (binding.value_rule)
	{
	case ValueRule::PassThrough:
	case ValueRule::Negate:
	case ValueRule::PressOnly:
		return true;
	case ValueRule::Constant:
		return std::isfinite(binding.constant);
	}
	return false;
}

/// @brief 檢查是否有重複的 DCS 識別碼，並回傳第一個重複項目。
DcsBridge::CommandTableValidation find_duplicate_binding()
{
	for (std::size_t index = 0; index < std::size(kBindings); ++index)
	{
		for (std::size_t other = index + 1; other < std::size(kBindings); ++other)
		{
			if (kBindings[index].dcs_id == kBindings[other].dcs_id)
			{
				return { DcsBridge::CommandBindingError::DuplicateId, kBindings[index].dcs_id };
			}
		}
	}
	return {};
}

/// @brief 檢查取值規則及識別碼唯一性並回傳第一個錯誤。
DcsBridge::CommandTableValidation inspect_command_bindings()
{
	for (const CommandBinding& binding : kBindings)
	{
		if (!has_valid_rule(binding))
		{
			return { DcsBridge::CommandBindingError::InvalidRule, binding.dcs_id };
		}
	}
	return find_duplicate_binding();
}

/// @brief 判斷命令是否由座艙處理或列為橋接層應忽略。
bool is_ignored_command(int command)
{
	for (const DcsIds::CommandRouting::Entry& entry : DcsIds::CommandRouting::CustomCommands)
	{
		if (entry.id == command)
		{
			return entry.route == DcsIds::CommandRouting::Route::Cockpit;
		}
	}

	// 檢查明列忽略的 DCS 命令
	for (const int ignored : DcsIds::CommandRouting::IgnoredDcsCommands)
	{
		if (ignored == command)
		{
			return true;
		}
	}
	return false;
}
}

namespace DcsBridge
{
CommandTableValidation validate_command_bindings()
{
	static const CommandTableValidation validation = []()
	{
		CommandTableValidation result = inspect_command_bindings();
		result.binding_count = std::size(kBindings);
		return result;
	}();
	return validation;
}

DcsCommandMapping inspect_command_binding(int command, float value)
{
	// 拒絕非有限輸入
	if (!std::isfinite(value))
	{
		return { DcsCommandMappingStatus::InvalidValue };
	}

	// 讀取繫結表驗證結果
	const CommandTableValidation validation = validate_command_bindings();
	if (validation.error != CommandBindingError::None)
	{
		return { DcsCommandMappingStatus::InvalidBindingTable, {}, validation };
	}
	for (const CommandBinding& binding : kBindings)
	{
		if (binding.dcs_id == command)
		{
			if (binding.value_rule == ValueRule::PressOnly && value <= 0.0f)
			{
				return { DcsCommandMappingStatus::IgnoredRelease };
			}
			return { DcsCommandMappingStatus::Mapped, { binding.command_id, mapped_value(binding, value) } };
		}
	}

	// 回報無對應繫結的命令
	return { DcsCommandMappingStatus::UnknownCommand };
}

DcsCommandMapping map_command(int command, float value)
{
	if (is_ignored_command(command))
	{
		return { DcsCommandMappingStatus::IgnoredCommand };
	}
	return inspect_command_binding(command, value);
}
}
