#pragma once

#include "../../Common/Units.h"
#include "FrameContracts.h"

#include <array>
#include <cstddef>
#include <variant>

namespace Core
{
/// @brief 系統流程的飛機狀態觀測，單位依欄位後綴。
/// 機體軸以右滾、抬頭及左偏航為正。獨立的磁航向以順時針方向增加。
struct AircraftObservation
{
	double altitude_asl_m = 0.0;
	double altitude_agl_m = 0.0;
	double atmosphere_density_kg_m3 = 0.0;
	double true_airspeed_mps = 0.0;
	double ground_speed_mps = 0.0;
	double indicated_airspeed_mps = 0.0;
	double vertical_speed_mps = 0.0;
	double mach = 0.0;
	double dynamic_pressure_pa = 0.0;
	double normal_acceleration_g = 0.0;
	double alpha_deg = 0.0;
	double beta_deg = 0.0;
	double world_yaw_rad = 0.0;
	double roll_rad = 0.0;
	double pitch_rad = 0.0;
	double roll_rate_rad_s = 0.0;
	double pitch_rate_rad_s = 0.0;
	double yaw_rate_rad_s = 0.0;
};

struct PilotControlSignal
{
	// 正規化操縱方向以拉桿、右滾及左偏航為正
	double pitch_axis_normalized = 0.0;
	double roll_axis_normalized = 0.0;
	double yaw_axis_normalized = 0.0;
	double pitch_trim_normalized = 0.0;
	double roll_trim_normalized = 0.0;
	double yaw_trim_normalized = 0.0;
};

/// @brief 飛控輸入的飛行觀測及氣壓高度、磁航向可用旗標。
struct FlightControlObservation
{
	double pressure_altitude_ft = 0.0;
	double indicated_airspeed_mps = 0.0;
	double vertical_speed_ft_s = 0.0;
	double mach = 0.0;
	double dynamic_pressure_pa = 0.0;
	double normal_acceleration_g = 0.0;
	double angle_of_attack_rad = 0.0;
	double sideslip_rad = 0.0;
	bool magnetic_heading_available = false;
	double magnetic_heading_deg = 0.0;
	double roll_rad = 0.0;
	double pitch_rad = 0.0;
	double roll_rate_rad_s = 0.0;
	double pitch_rate_rad_s = 0.0;
	double yaw_rate_rad_s = 0.0;
	bool pressure_altitude_available = false;
};

/// @brief 從飛機、大氣高度及磁航向觀測組合飛控資料，換算垂直速度與氣流角單位。
inline FlightControlObservation make_flight_control_observation(const AircraftObservation& source,
                                                                const PressureAltitudeObservation& pressure_altitude,
                                                                const MagneticHeadingObservation& heading)
{
	return { pressure_altitude.pressure_altitude_ft,
		     source.indicated_airspeed_mps,
		     Common::feet(source.vertical_speed_mps),
		     source.mach,
		     source.dynamic_pressure_pa,
		     source.normal_acceleration_g,
		     Common::rad(source.alpha_deg),
		     Common::rad(source.beta_deg),
		     heading.status.available,
		     heading.magnetic_heading_deg,
		     source.roll_rad,
		     source.pitch_rad,
		     source.roll_rate_rad_s,
		     source.pitch_rate_rad_s,
		     source.yaw_rate_rad_s,
		     pressure_altitude.status.available };
}

/// @brief 三軸舵面位置需求；無因次，範圍為 [-1, 1]。
/// 0 為中立，正負 1 為該方向完整名義行程；實際角度由致動器設定換算。
/// 正方向為抬頭、右滾與左偏航。
struct FlightControlActuatorCommand
{
	double symmetric_stabilator_demand_normalized = 0.0; ///< 對稱平尾的正規化位置需求。
	double differential_flaperon_demand_normalized = 0.0; ///< 差動襟副翼的正規化位置需求。
	double rudder_demand_normalized = 0.0; ///< 方向舵的正規化位置需求。
};

enum class FlightControlPositionLimit
{
	None,
	Negative,
	Positive
};

/// @brief 單一操縱面的實際角度、角速率及位置、速率限制狀態。
struct FlightControlSurfaceState
{
	double position_rad = 0.0;
	double rate_rad_s = 0.0;
	FlightControlPositionLimit position_limit = FlightControlPositionLimit::None;
	bool at_position_limit = false;
	bool rate_limited = false;
	bool saturated = false;
};

/// @brief 三軸操縱面位置及任一操縱面飽和的彙整旗標。
struct FlightControlActuatorState
{
	FlightControlSurfaceState symmetric_stabilator;
	FlightControlSurfaceState differential_flaperon;
	FlightControlSurfaceState rudder;
	bool any_saturated = false;
};

struct ThrottleLeverSignal
{
	double left_normalized = 0.0;
	double right_normalized = 0.0;
};

struct SecondaryControlPosition
{
	double flaps_position_normalized = 0.0;
	double slats_position_normalized = 0.0;
	double airbrake_position_normalized = 0.0;
};

struct SuspensionWheelData
{
	Common::Vec3 acting_force_body_n;
	double compression_m = 0.0;
	double force_magnitude_n = 0.0;
	bool weight_on_wheel = false;
};

/// @brief 起落架行程、轉向、煞車、逐輪懸吊與整體接地狀態。
struct LandingGearData
{
	double position_normalized = 0.0;
	double nose_wheel_steering_normalized = 0.0;
	double brake_left_normalized = 0.0;
	double brake_right_normalized = 0.0;
	std::array<double, kFrameSuspensionWheelCount> wheel_radius_m = {};
	std::array<double, kFrameSuspensionWheelCount> wheel_spin_phase_0_1 = {};
	std::array<SuspensionWheelData, kFrameSuspensionWheelCount> suspension = {};
	bool any_weight_on_wheels = false;
	bool on_ground = false;
	// 起落架手柄位置
	bool handle_down = false;
};

struct EngineChannelData
{
	bool switch_on = false;
	double throttle_input_normalized = 0.0;
	double throttle_output_normalized = 0.0;
	double power_readout_normalized = 0.0;
	double afterburner_ratio_0_1 = 0.0;
	bool afterburner_lit = false;
	double nozzle_aperture_normalized = 0.0;
	double condition_0_1 = 1.0;
};

struct EngineData
{
	EngineChannelData left;
	EngineChannelData right;
	bool thrust_inhibited = false;
};

struct FuelDemand
{
	double flow_rate_kg_s = 0.0;
};

struct FuelData
{
	double internal_fuel_kg = 0.0;
	double external_fuel_kg = 0.0;
	double total_fuel_flow_kg_s = 0.0;
	double consumed_mass_kg = 0.0;
};

struct AirframeIntegrity
{
	double left_wing_0_1 = 1.0;
	double right_wing_0_1 = 1.0;
	double tail_0_1 = 1.0;
};

struct PropulsionTestIntent
{
	bool thrust_cut_requested = false;
};

enum class AircraftDataId
{
	FrameInput,
	AircraftObservation,
	FlightControlObservation,
	PilotControlSignal,
	FlightControlActuatorCommand,
	FlightControlActuatorState,
	ThrottleLeverSignal,
	SecondaryControlPosition,
	LandingGearData,
	EngineData,
	FuelDemand,
	FuelData,
	AirframeIntegrity,
	DigitalFlightControlComputerSnapshot,
	AutomaticFlightControlSnapshot,
	PropulsionTestIntent,
	Count
};

/// @brief 綁定資料型別、儲存槽識別碼與名稱的系統資料鍵。
template <typename T> struct AircraftDataKey
{
	AircraftDataId id;
	const char* name;
};

namespace AircraftDataKeys
{
inline constexpr AircraftDataKey<FrameInput> kFrameInput = { AircraftDataId::FrameInput, "frame_input" };

inline constexpr AircraftDataKey<AircraftObservation> kAircraftObservation = { AircraftDataId::AircraftObservation,
	                                                                           "aircraft_observation" };

inline constexpr AircraftDataKey<FlightControlObservation> kFlightControlObservation = {
	AircraftDataId::FlightControlObservation,
	"flight_control_observation"
};

inline constexpr AircraftDataKey<PilotControlSignal> kPilotControlSignal = { AircraftDataId::PilotControlSignal,
	                                                                         "pilot_control_signal" };

inline constexpr AircraftDataKey<FlightControlActuatorCommand> kFlightControlActuatorCommand = {
	AircraftDataId::FlightControlActuatorCommand,
	"flight_control_actuator_command"
};

inline constexpr AircraftDataKey<FlightControlActuatorState> kFlightControlActuatorState = {
	AircraftDataId::FlightControlActuatorState,
	"flight_control_actuator_state"
};

inline constexpr AircraftDataKey<ThrottleLeverSignal> kThrottleLeverSignal = { AircraftDataId::ThrottleLeverSignal,
	                                                                           "throttle_lever_signal" };

inline constexpr AircraftDataKey<SecondaryControlPosition> kSecondaryControlPosition = {
	AircraftDataId::SecondaryControlPosition,
	"secondary_control_position"
};

inline constexpr AircraftDataKey<LandingGearData> kLandingGearData = { AircraftDataId::LandingGearData,
	                                                                   "landing_gear_data" };

inline constexpr AircraftDataKey<EngineData> kEngineData = { AircraftDataId::EngineData, "engine_data" };

inline constexpr AircraftDataKey<FuelDemand> kFuelDemand = { AircraftDataId::FuelDemand, "fuel_demand" };

inline constexpr AircraftDataKey<FuelData> kFuelData = { AircraftDataId::FuelData, "fuel_data" };

inline constexpr AircraftDataKey<AirframeIntegrity> kAirframeIntegrity = { AircraftDataId::AirframeIntegrity,
	                                                                       "airframe_integrity" };

inline constexpr AircraftDataKey<DigitalFlightControlComputerSnapshot> kDigitalFlightControlComputerSnapshot = {
	AircraftDataId::DigitalFlightControlComputerSnapshot,
	"digital_flight_control_computer_snapshot"
};

inline constexpr AircraftDataKey<AutomaticFlightControlSnapshot> kAutomaticFlightControlSnapshot = {
	AircraftDataId::AutomaticFlightControlSnapshot,
	"automatic_flight_control_snapshot"
};

inline constexpr AircraftDataKey<PropulsionTestIntent> kPropulsionTestIntent = { AircraftDataId::PropulsionTestIntent,
	                                                                             "propulsion_test_intent" };
}

using AircraftDataValue = std::variant<FrameInput,
                                       AircraftObservation,
                                       FlightControlObservation,
                                       PilotControlSignal,
                                       FlightControlActuatorCommand,
                                       FlightControlActuatorState,
                                       ThrottleLeverSignal,
                                       SecondaryControlPosition,
                                       LandingGearData,
                                       EngineData,
                                       FuelDemand,
                                       FuelData,
                                       AirframeIntegrity,
                                       DigitalFlightControlComputerSnapshot,
                                       AutomaticFlightControlSnapshot,
                                       PropulsionTestIntent>;

inline constexpr std::size_t kAircraftDataSlotCount = static_cast<std::size_t>(AircraftDataId::Count);
}
