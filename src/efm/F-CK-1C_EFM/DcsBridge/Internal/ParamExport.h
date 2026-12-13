#pragma once

#include "../../Common/Clamp.h"
#include "../../Core/Contracts/FrameContracts.h"
#include "../../DcsIds/ParamIds.h"
#include <cmath>
#include <optional>

namespace DcsBridge
{
/// @brief 畫面輸出中可由 DCS 參數索引查詢的資料。
struct ParamExportState
{
	bool suspension_feedback_available;
	bool atmosphere_available;
	bool any_weight_on_wheels;
	double gear_position_normalized;
	double nose_wheel_steering_normalized;
	double wheel_spin_phase_0_1[3];
	double wheel_brake_left_normalized;
	double wheel_brake_right_normalized;
	double pitch_input_normalized;
	double roll_input_normalized;
	double yaw_input_normalized;
	bool left_engine_switch;
	bool right_engine_switch;
	double left_throttle_input_normalized;
	double right_throttle_input_normalized;
	double left_throttle_output_normalized;
	double right_throttle_output_normalized;
	double left_engine_power_readout_normalized;
	double right_engine_power_readout_normalized;
	double left_thrust_force_n;
	double right_thrust_force_n;
	double atmosphere_temperature_k;
	double internal_fuel_kg;
	double total_fuel_kg;
	double total_fuel_flow_kg_s;
};

/// @brief 從畫面輸出擷取參數值與懸吊及大氣資料的可用狀態。
inline ParamExportState make_param_export_state(const Core::FrameOutput& output)
{
	// 任一輪的懸吊回報可用
	const bool suspension_available =
	    output.availability.suspension[0] || output.availability.suspension[1] || output.availability.suspension[2];

	// DCS 參數所需的畫面輸出
	return { suspension_available,
		     output.availability.atmosphere,
		     output.suspension.any_weight_on_wheels,
		     output.landing_gear.gear_position_normalized,
		     output.landing_gear.nose_wheel_steering_normalized,
		     { output.landing_gear.wheel_spin_phase_0_1[0],
		       output.landing_gear.wheel_spin_phase_0_1[1],
		       output.landing_gear.wheel_spin_phase_0_1[2] },
		     output.landing_gear.brake_left_normalized,
		     output.landing_gear.brake_right_normalized,
		     output.controls.pitch_input_normalized,
		     output.controls.roll_input_normalized,
		     output.controls.yaw_input_normalized,
		     output.engines[0].switch_on,
		     output.engines[1].switch_on,
		     output.engines[0].throttle_input_normalized,
		     output.engines[1].throttle_input_normalized,
		     output.engines[0].throttle_output_normalized,
		     output.engines[1].throttle_output_normalized,
		     output.engines[0].power_readout_normalized,
		     output.engines[1].power_readout_normalized,
		     output.engines[0].thrust_force_n,
		     output.engines[1].thrust_force_n,
		     output.flight.atmosphere_temperature_k,
		     output.fuel.internal_fuel_kg,
		     output.fuel.total_fuel_kg,
		     output.fuel.total_fuel_flow_kg_s };
}

/// @brief 部分 DCS 參數所依賴的執行期資料類別。
enum class ParamDataCategory
{
	Atmosphere,
	Suspension
};

/// @brief 回傳資料類別的事件記錄名稱。
inline const char* param_data_category_name(ParamDataCategory category)
{
	switch (category)
	{
	case ParamDataCategory::Atmosphere:
		return "atmosphere";
	case ParamDataCategory::Suspension:
		return "suspension";
	}
	return "unknown";
}

/// @brief 依索引與畫面可用狀態回傳缺漏的資料類別，資料可用或無相依項目時回傳空值。
inline std::optional<ParamDataCategory> missing_param_data(unsigned index, const ParamExportState& state)
{
	using namespace DcsIds::Params;
	switch (index)
	{
	case NoseWheelYaw:
		if (!state.suspension_feedback_available)
		{
			return ParamDataCategory::Suspension;
		}
		return std::nullopt;
	case LeftEngineTemperature:
	case RightEngineTemperature:
		if (!state.atmosphere_available)
		{
			return ParamDataCategory::Atmosphere;
		}
		return std::nullopt;
	default:
		return std::nullopt;
	}
}

/// @brief DCS 顯示用的雙發核心與風扇轉速，包含相對值與 RPM。
struct EngineDisplayState
{
	double left_core_related_rpm_0_1 = 0.0;
	double right_core_related_rpm_0_1 = 0.0;
	double left_fan_related_rpm_0_1 = 0.0;
	double right_fan_related_rpm_0_1 = 0.0;
	double left_core_rpm = 0.0;
	double right_core_rpm = 0.0;
	double left_fan_rpm = 0.0;
	double right_fan_rpm = 0.0;
};

constexpr double kIdleRelatedRpm0To1 = 0.675;
constexpr double kNominalCoreRpm = 14710.0;
constexpr double kNominalFanRpm = 8215.0;
constexpr double kEngineCombustionScale = 2.0;
constexpr double kEngineTemperatureRiseC = 500.0;
constexpr double kEngineTemperatureExponent = 3.0;
constexpr double kKelvinToCelsiusOffset = 273.15;
constexpr double kPerEngineFuelFlowShare = 0.5;
constexpr double kUnsupportedAltimeterPressureCompatibilityMmHg = 760.0;

/// @brief 將正規化引擎功率讀值映射至以怠速為分界的相對轉速。
inline double engine_display_related_rpm(double core_readout)
{
	const double clamped = Common::limit(core_readout, 0.0, 1.0);
	if (clamped <= 0.5)
	{
		return (clamped / 0.5) * kIdleRelatedRpm0To1;
	}
	return kIdleRelatedRpm0To1 + ((clamped - 0.5) / 0.5) * (1.0 - kIdleRelatedRpm0To1);
}

/// @brief 從雙發功率讀值與開關狀態計算相對轉速及 RPM。
inline EngineDisplayState make_engine_display_state(const ParamExportState& state)
{
	EngineDisplayState display;
	// 核心相對轉速
	display.left_core_related_rpm_0_1 = engine_display_related_rpm(state.left_engine_power_readout_normalized);
	display.right_core_related_rpm_0_1 = engine_display_related_rpm(state.right_engine_power_readout_normalized);

	// 風扇相對轉速受引擎開關控制
	display.left_fan_related_rpm_0_1 = state.left_engine_switch ? display.left_core_related_rpm_0_1 : 0.0;
	display.right_fan_related_rpm_0_1 = state.right_engine_switch ? display.right_core_related_rpm_0_1 : 0.0;

	// 以額定轉速換算顯示用 RPM
	display.left_core_rpm = display.left_core_related_rpm_0_1 * kNominalCoreRpm;
	display.right_core_rpm = display.right_core_related_rpm_0_1 * kNominalCoreRpm;
	display.left_fan_rpm = display.left_fan_related_rpm_0_1 * kNominalFanRpm;
	display.right_fan_rpm = display.right_fan_related_rpm_0_1 * kNominalFanRpm;
	return display;
}

/// @brief 依索引回傳鼻輪轉向、輪轉相位或起落架伸出量，其他索引回傳空值。
inline std::optional<double> lookup_wheel_motion(unsigned index, const ParamExportState& state)
{
	using namespace DcsIds::Params;
	switch (index)
	{
	case NoseWheelYaw:
	{
		// 有效的輪載狀態
		const bool wow = state.suspension_feedback_available && state.any_weight_on_wheels;
		return wow && state.gear_position_normalized > 0.5 ? state.nose_wheel_steering_normalized : 0.0;
	}
	case NoseWheelSpin:
		return state.wheel_spin_phase_0_1[0];
	case LeftWheelSpin:
		return state.wheel_spin_phase_0_1[1];
	case RightWheelSpin:
		return state.wheel_spin_phase_0_1[2];
	case NoseGearPostState:
	case LeftGearPostState:
	case RightGearPostState:
		return state.gear_position_normalized;
	default:
		return std::nullopt;
	}
}

/// @brief 依索引回傳輪煞車或防滑輸出，其他索引回傳空值。
inline std::optional<double> lookup_wheel_brakes(unsigned index, const ParamExportState& state)
{
	using namespace DcsIds::Params;
	switch (index)
	{
	case NoseBrakeMoment:
		return 0.0;
	case LeftBrakeMoment:
	case WheelBrakeLeft:
	case WheelBrakeCommandLeft:
		return Common::limit(state.wheel_brake_left_normalized, 0.0, 1.0);
	case RightBrakeMoment:
	case WheelBrakeRight:
	case WheelBrakeCommandRight:
		return Common::limit(state.wheel_brake_right_normalized, 0.0, 1.0);
	case AntiSkidEnable:
		return 1.0;
	default:
		return std::nullopt;
	}
}

/// @brief 依索引回傳限制在 DCS 輸入範圍的操縱值，其他索引回傳空值。
inline std::optional<double> lookup_flight_controls(unsigned index, const ParamExportState& state)
{
	using namespace DcsIds::Params;
	switch (index)
	{
	case StickPitch:
		return Common::limit(state.pitch_input_normalized, -1.0, 1.0);
	case StickRoll:
		return Common::limit(state.roll_input_normalized, -1.0, 1.0);

	// 方向舵踏板與偏航輸入的正向相反
	case RudderPedals:
		return Common::limit(-state.yaw_input_normalized, -1.0, 1.0);

	// 油門範圍依各發開關狀態決定
	case ThrottleLeft:
		return state.left_engine_switch ? Common::limit(state.left_throttle_input_normalized, 0.1, 1.0)
		                                : Common::limit(state.left_throttle_input_normalized, 0.0, 0.1);
	case ThrottleRight:
		return state.right_engine_switch ? Common::limit(state.right_throttle_input_normalized, 0.1, 1.0)
		                                 : Common::limit(state.right_throttle_input_normalized, 0.0, 0.1);
	default:
		return std::nullopt;
	}
}

/// @brief 依索引回傳燃油量或機上服務相容值，其他索引回傳空值。
inline std::optional<double> lookup_aircraft_services(unsigned index, const ParamExportState& state)
{
	using namespace DcsIds::Params;
	switch (index)
	{
	case InternalFuel:
		return state.internal_fuel_kg;
	case TotalFuel:
		return state.total_fuel_kg;

	// 機上服務的固定相容值
	case OxygenSupply:
		return 101000.0;
	case FlowVelocity:
		return 10.0;
	case ApuRpm:
	case ApuRelatedRpm:
		return 1.0;
	case ApuThrust:
	case ApuRelatedThrust:
		return 0.0;
	default:
		return std::nullopt;
	}
}

/// @brief 依索引回傳引擎相容值或按雙發均分的流量，其他索引回傳空值。
inline std::optional<double> lookup_engine_compatibility(unsigned index, const ParamExportState& state)
{
	using namespace DcsIds::Params;
	switch (index)
	{
	case ApuCoreRelatedRpm:
		// 輔助動力單元核心轉速相容值
		return 1.0;
	case LeftEngineFuelFlow:
	case RightEngineFuelFlow:
		// 各發燃油流量取總流量的一半
		return state.total_fuel_flow_kg_s * kPerEngineFuelFlowShare;
	case LeftPropellerPitch:
	case RightPropellerPitch:
		// 渦輪扇發動機的螺旋槳桿距相容值
		return 0.0;
	case LeftEngineFanPhase:
	case RightEngineFanPhase:
		// 風扇轉相位相容值
		return 0.0;
	case LeftEngineFlowSpeedCompatibility:
	case RightEngineFlowSpeedCompatibility:
		// SDK 未命名的引擎流速相容索引
		return 0.0;
	default:
		return std::nullopt;
	}
}

/// @brief 依索引回傳主輪轉向及輪轉相位的零值相容輸出，其他索引回傳空值。
inline std::optional<double> lookup_wheel_compatibility(unsigned index)
{
	using namespace DcsIds::Params;
	switch (index)
	{
	case LeftMainWheelYawCompatibility:
	case RightMainWheelYawCompatibility:
		// 主輪獨立轉向相容值
		return 0.0;
	case LeftWheelSpin:
	case RightWheelSpin:
		// 主輪轉相位相容值優先於畫面資料
		return 0.0;
	default:
		return std::nullopt;
	}
}

/// @brief 力回饋索引一律回傳零，其他索引回傳空值。
inline std::optional<double> lookup_force_feedback_compatibility(unsigned index)
{
	using namespace DcsIds::Params;
	switch (index)
	{
	case PitchForceCenter:
	case PitchForceFactor:
	case PitchForceShakeAmplitude:
	case PitchForceShakeFrequency:
	case RollForceCenter:
	case RollForceFactor:
	case RollForceShakeAmplitude:
	case RollForceShakeFrequency:
		return 0.0;
	default:
		return std::nullopt;
	}
}

/// @brief 依索引回傳座艙壓力、加油控制及未命名索引的相容值，其他索引回傳空值。
inline std::optional<double> lookup_misc_system_compatibility(unsigned index)
{
	using namespace DcsIds::Params;
	switch (index)
	{
	case CockpitPressurization:
		// 座艙增壓相容值
		return 0.0;
	case CockpitAltimeterPressureSetting:
		// 高度表壓力的標準大氣相容值
		return kUnsupportedAltimeterPressureCompatibilityMmHg;
	case InterruptRefuel:
		// 不要求 DCS 中斷加油
		return 0.0;
	case UnknownCompatibility2134:
	case UnknownCompatibility2135:
	case UnknownCompatibility2136:
	case UnknownCompatibility2137:
		// DCS 查詢且 SDK 未命名的相容索引
		return 0.0;
	default:
		return std::nullopt;
	}
}

/// @brief 依序查詢起落架、力回饋與其他系統的相容值，索引未對應輸出時回傳空值。
inline std::optional<double> lookup_system_compatibility(unsigned index)
{
	std::optional<double> result = lookup_wheel_compatibility(index);
	if (result)
		return result;
	result = lookup_force_feedback_compatibility(index);
	if (result)
		return result;
	return lookup_misc_system_compatibility(index);
}

/// @brief 以大氣溫度為基準，依正規化功率估算引擎顯示溫度，單位為攝氏。
inline double engine_temperature_c(double power_readout_normalized, double atmosphere_temperature_k)
{
	const double atmosphere_temperature_c = atmosphere_temperature_k - kKelvinToCelsiusOffset;
	return std::pow(power_readout_normalized, kEngineTemperatureExponent) * kEngineTemperatureRiseC +
	       atmosphere_temperature_c;
}

/// @brief 依索引回傳左發核心或風扇轉速，其他索引回傳空值。
inline std::optional<double> lookup_left_engine_speed(unsigned index, const EngineDisplayState& display)
{
	using namespace DcsIds::Params;
	switch (index)
	{
	case LeftEngineCoreRpm:
		return display.left_core_rpm;
	case LeftEngineRpm:
		return display.left_fan_rpm;
	case LeftEngineRelatedRpm:
		return display.left_fan_related_rpm_0_1;
	case LeftEngineCoreRelatedRpm:
		return display.left_core_related_rpm_0_1;
	default:
		return std::nullopt;
	}
}

/// @brief 依索引回傳左發燃燒指示、推力或溫度，其他索引回傳空值。
inline std::optional<double> lookup_left_engine_output(unsigned index, const ParamExportState& state)
{
	using namespace DcsIds::Params;
	switch (index)
	{
	case LeftEngineCombustion:
		return state.left_engine_switch
		           ? Common::limit(state.left_engine_power_readout_normalized * kEngineCombustionScale, 0.0, 1.0)
		           : 0.0;
	case LeftEngineRelatedThrust:
	case LeftEngineCoreRelatedThrust:
		return state.left_throttle_output_normalized;
	case LeftEngineCoreThrust:
	case LeftEngineThrust:
		return state.left_thrust_force_n;
	case LeftEngineTemperature:
		return engine_temperature_c(state.left_engine_power_readout_normalized, state.atmosphere_temperature_k);
	default:
		return std::nullopt;
	}
}

/// @brief 依索引回傳右發核心或風扇轉速，其他索引回傳空值。
inline std::optional<double> lookup_right_engine_speed(unsigned index, const EngineDisplayState& display)
{
	using namespace DcsIds::Params;
	switch (index)
	{
	case RightEngineCoreRpm:
		return display.right_core_rpm;
	case RightEngineRpm:
		return display.right_fan_rpm;
	case RightEngineRelatedRpm:
		return display.right_fan_related_rpm_0_1;
	case RightEngineCoreRelatedRpm:
		return display.right_core_related_rpm_0_1;
	default:
		return std::nullopt;
	}
}

/// @brief 依索引回傳右發燃燒指示、推力或溫度，其他索引回傳空值。
inline std::optional<double> lookup_right_engine_output(unsigned index, const ParamExportState& state)
{
	using namespace DcsIds::Params;
	switch (index)
	{
	case RightEngineCombustion:
		return state.right_engine_switch
		           ? Common::limit(state.right_engine_power_readout_normalized * kEngineCombustionScale, 0.0, 1.0)
		           : 0.0;
	case RightEngineRelatedThrust:
	case RightEngineCoreRelatedThrust:
		return state.right_throttle_output_normalized;
	case RightEngineCoreThrust:
	case RightEngineThrust:
		return state.right_thrust_force_n;
	case RightEngineTemperature:
		return engine_temperature_c(state.right_engine_power_readout_normalized, state.atmosphere_temperature_k);
	default:
		return std::nullopt;
	}
}

/// @brief 依索引查詢畫面輸出或優先採用相容值，索引未對應輸出時回傳空值。
inline std::optional<double> get_param(unsigned index, const ParamExportState& state)
{
	// 相容索引優先採用相容值
	std::optional<double> result = lookup_engine_compatibility(index, state);
	if (result)
		return result;
	result = lookup_system_compatibility(index);
	if (result)
		return result;

	// 查詢起落架與煞車輸出
	result = lookup_wheel_motion(index, state);
	if (result)
		return result;
	result = lookup_wheel_brakes(index, state);
	if (result)
		return result;

	// 查詢操縱與機上服務輸出
	result = lookup_flight_controls(index, state);
	if (result)
		return result;
	result = lookup_aircraft_services(index, state);
	if (result)
		return result;

	// 由畫面資料取得雙發轉速與引擎輸出
	const EngineDisplayState display = make_engine_display_state(state);
	result = lookup_left_engine_speed(index, display);
	if (result)
		return result;
	result = lookup_left_engine_output(index, state);
	if (result)
		return result;
	result = lookup_right_engine_speed(index, display);
	if (result)
		return result;
	return lookup_right_engine_output(index, state);
}

/// @brief DCS 參數查詢結果的種類。
enum class ParamExportStatus
{
	Value,
	StartCompatibility,
	Unknown,
	MissingRuntimeData
};

/// @brief 參數解析結果，包含數值、狀態及缺漏資料類別。
struct ParamExportResult
{
	ParamExportStatus status = ParamExportStatus::Unknown;
	double value = 0.0;
	std::optional<ParamDataCategory> missing_data;
};

/// @brief 大氣與鼻輪懸吊資料是否曾可用，供識別啟動階段的缺漏。
struct ParamExportAvailabilityHistory
{
	bool atmosphere_available = false;
	bool nose_suspension_available = false;
};

/// @brief 將畫面回報的大氣與鼻輪懸吊可用狀態納入累積紀錄。
inline void observe_param_export_availability(ParamExportAvailabilityHistory& history,
                                              const Core::FrameDataAvailability& availability)
{
	history.atmosphere_available = history.atmosphere_available || availability.atmosphere;
	history.nose_suspension_available = history.nose_suspension_available || availability.suspension[0];
}

/// @brief 查詢指定類別是否曾可用，懸吊類別以鼻輪回報為準。
inline bool was_param_data_available(const ParamExportAvailabilityHistory& history, ParamDataCategory category)
{
	switch (category)
	{
	case ParamDataCategory::Atmosphere:
		return history.atmosphere_available;
	case ParamDataCategory::Suspension:
		return history.nose_suspension_available;
	default:
		return false;
	}
}

/// @brief 對 DCS 啟動時可用零值替代的索引回傳零，其他索引回傳空值。
inline std::optional<double> lookup_start_compatibility(unsigned index)
{
	using namespace DcsIds::Params;
	switch (index)
	{
	case NoseWheelYaw:
	case LeftEngineTemperature:
	case RightEngineTemperature:
		return 0.0;
	default:
		return std::nullopt;
	}
}

/// @brief 依參數索引、畫面輸出與資料可用紀錄，區分有效值、啟動相容值、未知索引及執行期缺漏。
inline ParamExportResult resolve_param(unsigned index,
                                       const Core::FrameOutput& output,
                                       const ParamExportAvailabilityHistory& history)
{
	// 檢查參數所需的畫面資料
	const ParamExportState state = make_param_export_state(output);
	const std::optional<ParamDataCategory> missing = missing_param_data(index, state);
	if (missing)
	{
		// 以資料從未可用判斷是否採用啟動相容值
		const std::optional<double> compatibility = lookup_start_compatibility(index);
		if (compatibility && !was_param_data_available(history, *missing))
		{
			return { ParamExportStatus::StartCompatibility, *compatibility, missing };
		}
		return { ParamExportStatus::MissingRuntimeData, 0.0, missing };
	}

	// 查詢資料完整的參數
	const std::optional<double> value = get_param(index, state);
	return value ? ParamExportResult{ ParamExportStatus::Value, *value } : ParamExportResult{};
}
}
