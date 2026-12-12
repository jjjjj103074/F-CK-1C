#pragma once
#include "WeaponContracts.h"

#include "MissionActions.h"
#include "ExternalActions.h"
#include "RadarCommands.h"
#include "CountermeasureContracts.h"
#include "DisplayContracts.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace Core
{
enum class ObservationInvalidReason
{
	None = 0,
	NotProvided = 1,
	ParameterUnavailable = 2,
	InvalidNumeric = 3,
	InvalidRevision = 4,
	StationApiError = 5,
	InvalidPayload = 6,
	Stale = 7
};

enum class RadarMode
{
	Off = 0,
	Search = 1,
	LockAttempt = 2,
	SingleTargetTrack = 3
};

enum class AutomaticFlightControlVerticalMode
{
	Off = 0,
	PitchAttitudeHold = 1,
	AltitudeHold = 2
};

enum class AutomaticFlightControlLateralMode
{
	Off = 0,
	RollAttitudeHold = 1,
	HeadingSelect = 2
};

enum class AutomaticFlightControlReason
{
	None = 0,
	Commanded = 1,
	BelowMinimumIndicatedAirspeed = 2,
	WeightOnWheels = 3,
	RollLimit = 4,
	PitchLimit = 5,
	MachLimit = 6,
	MagneticHeadingUnavailable = 7,
	PressureAltitudeUnavailable = 8
};

enum class FlightControlAuthorityState
{
	Manual,
	Automatic,
	Bypassed,
	StickSteering
};

enum class FlightControlReferenceSource
{
	Manual,
	Automatic
};

enum class FlightControlVerticalReferenceType
{
	None,
	PitchAttitude,
	VerticalSpeed
};

enum class FlightControlLongitudinalCommandMode
{
	NormalAcceleration,
	PitchRate
};

enum class FlightControlConstraintReason
{
	None,
	GuidanceBankLimit,
	GuidanceLoadFactorLimit,
	LateralConstrainedByVerticalAuthority,
	VerticalReferenceUnmaintainable,
	HardAngleOfAttackLimit,
	HardLoadFactorLimit,
	HardRateLimit,
	ActuatorAuthority
};

enum class FlightControlDegradationReason
{
	None,
	SustainedVerticalTrackingFailure,
	SustainedLateralTrackingFailure,
	SustainedActuatorSaturation,
	MagneticHeadingUnavailable,
	PressureAltitudeUnavailable
};

enum class FlightControlDisconnectReason
{
	None,
	PilotCommand,
	SafetyCondition,
	InvalidInput
};

enum class MasterArmMode
{
	Off = 0,
	Simulation = 1,
	On = 2
};

/// @brief 駕駛選擇的一般任務主模式。
enum class MasterMode
{
	Navigation = 0,
	AirToAir = 1,
	AirToGround = 2
};

/// @brief 油門三段開關選擇的空戰超控；中央位置恢復一般主模式。
enum class OverrideMode
{
	None = 0,
	Dogfight = 1,
	Missile = 2
};

/// @brief 目前生效的操作配置，數值對應座艙參數。
enum class OperatingMode
{
	Navigation = 0,
	Dogfight = 1,
	MissileOverride = 2,
	AirToAir = 3,
	AirToGround = 4
};

/// @brief 判斷操作配置是否提供空對空武器操作。
constexpr bool is_air_to_air_mode(OperatingMode mode) noexcept
{
	return mode == OperatingMode::AirToAir || mode == OperatingMode::Dogfight || mode == OperatingMode::MissileOverride;
}

using AirToAirSubmode = TargetAcquisitionMode;

enum class HmcsDisplayMode
{
	Screen = 0,
	VirtualReality = 1
};

struct ObservationStatus
{
	bool available = false;
	std::uint64_t revision = 0;
	ObservationInvalidReason invalid_reason = ObservationInvalidReason::NotProvided;
};

struct MagneticHeadingObservation
{
	ObservationStatus status;
	double magnetic_heading_deg = 0.0;
};

struct PressureAltitudeObservation
{
	ObservationStatus status;
	double pressure_altitude_ft = 0.0;
};

/// @brief 一次原生雷達回波及其來源欄位編號。
struct RadarSearchReturn
{
	unsigned source_slot = 0;
	double azimuth_rad = 0.0;
	double elevation_rad = 0.0;
	double range_m = 0.0;
	double age_s = 0.0;
};

struct RadarObservation
{
	ObservationStatus status;
	RadarMode mode = RadarMode::Off;
	double stt_azimuth_rad = 0.0;
	double stt_elevation_rad = 0.0;
	double stt_range_m = 0.0;
	double tdc_azimuth_rad = 0.0;
	bool tdc_available = false;
	double tdc_range_m = 0.0;
	bool scan_available = false;
	double scan_azimuth_center_rad = 0.0;
	double scan_elevation_center_rad = 0.0;
	double scan_azimuth_width_rad = 0.0;
	double scan_elevation_height_rad = 0.0;
	std::vector<RadarSearchReturn> search_returns;
};

/// @brief 全域武器介面回報的 IR 鎖定、要求方向與目標方向。
struct IrSeekerObservation
{
	ObservationStatus status;
	bool locked = false;
	double desired_azimuth_rad = 0.0;
	double desired_elevation_rad = 0.0;
	double target_azimuth_rad = 0.0;
	double target_elevation_rad = 0.0;
	bool control_available = false;
	bool self_track_enabled = false;
	int native_mode = -1;
	int control_status = 0;
	std::uint64_t control_revision = 0;
	int control_station = -1;
	std::uint64_t control_load_revision = 0;
};

enum class IrSeekerMode
{
	Boresight = 1,
	Slave,
	Automatic
};

/// @brief 選中武器的尋標器要求；SM 以掛點及掛載版本維持控制對象。
struct IrSeekerControl
{
	std::uint64_t revision = 0;
	bool active = false;
	bool uncaged = false;
	bool radar_slaved = false;
	int station = -1;
	std::uint64_t load_revision = 0;
	double azimuth_rad = 0.0, elevation_rad = 0.0;
	IrSeekerMode mode = IrSeekerMode::Boresight;
	bool auto_hold = false;
};

inline constexpr std::size_t kWeaponStationCount = 9;

/// @brief 固定掛點的掛載配置；數量及觀測有效性分別保存。
enum class StoreConfiguration
{
	Unknown,
	Empty,
	Clean,
	Equipped
};

struct WeaponStationSample
{
	StoreConfiguration configuration = StoreConfiguration::Unknown;
	int count = 0;
	WeaponCategory category = WeaponCategory::Other;
	WeaponRole role = WeaponRole::Other;
	std::string weapon_identifier;
	std::string weapon_type_identifier; ///< 來源類型的完整不透明識別，供掛載比對。
	std::string station_name; ///< 機型定義提供的固定掛點名稱。
};

struct WeaponStationObservation
{
	ObservationStatus status;
	std::array<WeaponStationSample, kWeaponStationCount> stations{};
	// 最近一次成功執行的轉接器選站要求。
	std::optional<int> selected_station;
	std::uint64_t selection_ack_revision = 0;
	std::uint64_t rearm_revision = 0;
};

/// @brief 固定掛點的最近觀測；有效性與最後一次有效資料分別保存。
struct StoreStationState
{
	int station_index = 0;
	std::string station_name;
	StoreConfiguration configuration = StoreConfiguration::Unknown;
	int count = 0;
	WeaponCategory category = WeaponCategory::Unknown;
	WeaponRole role = WeaponRole::Unknown;
	std::string weapon_identifier;
	std::string weapon_type_identifier;
	std::uint64_t load_revision = 0; ///< 掛載更換或重新掛彈時遞增。
	WeaponDefinitionRef weapon;
	ObservationStatus observation;
	std::optional<std::chrono::nanoseconds> last_observed_at;
};

/// @brief 全部固定掛點、觀測批次及內容變更版本。
struct StoresInventorySnapshot
{
	StoresInventorySnapshot()
	{
		for (std::size_t i = 0; i < stations.size(); ++i)
			stations[i].station_index = static_cast<int>(i);
	}

	std::array<StoreStationState, kWeaponStationCount> stations{};
	ObservationStatus observation;
	std::optional<std::chrono::nanoseconds> last_observed_at;
	std::uint64_t last_observed_revision = 0; ///< 最近一次有效來源批次。
	std::uint64_t revision = 0; ///< 掛載內容或觀測有效性改變時遞增。
	std::uint64_t rearm_revision = 0;
};

enum class AmmunitionSource
{
	Unknown,
	Native
};

/// @brief 原生機砲彈量的一次完整觀測。
struct GunAmmunitionObservation
{
	ObservationStatus status;
	int count = 0;
};

/// @brief 保存最近有效彈量、來源時間及目前有效性。
struct GunAmmunitionState
{
	std::optional<int> count;
	AmmunitionSource source = AmmunitionSource::Unknown;
	ObservationStatus observation;
	std::optional<std::chrono::nanoseconds> last_observed_at;
	std::uint64_t last_observed_revision = 0;
	std::uint64_t revision = 0; ///< 彈量、來源或有效性改變時遞增。
};

struct CockpitObservation
{
	MagneticHeadingObservation magnetic_heading;
	RadarObservation radar;
	IrSeekerObservation ir_seeker;
	WeaponStationObservation weapon_stations;
	GunAmmunitionObservation gun_ammunition;
	PressureAltitudeObservation pressure_altitude;
	MissionAdapterObservation mission_adapter;
	ExternalActionFeedback external_action_feedback;
	CountermeasureObservation countermeasures;
};

struct SnapshotStatus
{
	bool available = false;
	std::uint64_t revision = 0;
};

struct DigitalFlightControlComputerSnapshot
{
	SnapshotStatus status;
	std::uint64_t flight_control_tick = 0;
	std::uint64_t pilot_shaping_update_count = 0;
	std::uint64_t pilot_shaping_last_update_tick = 0;
	std::uint64_t pilot_shaping_age_ticks = 0;
	std::uint64_t gain_schedule_update_count = 0;
	std::uint64_t gain_schedule_last_update_tick = 0;
	std::uint64_t gain_schedule_age_ticks = 0;
	double conditioned_pitch_input_normalized = 0.0;
	double conditioned_roll_input_normalized = 0.0;
	double conditioned_yaw_input_normalized = 0.0;
	double filtered_normal_acceleration_g = 1.0;
	double active_command_gain = 0.0;
	double active_damping_gain = 0.0;
	double active_limiter_gain = 0.0;
	bool cat3_selected = false;
	double stores_transition_0_1 = 0.0;
	bool developer_direct_control_law_active = false;
	bool developer_g_limiter_override_available = false;
	bool developer_g_limiter_override_active = false;
	bool angle_of_attack_limit_active = false;
	FlightControlLongitudinalCommandMode longitudinal_command_mode =
	    FlightControlLongitudinalCommandMode::NormalAcceleration;
	bool longitudinal_mode_transition_active = false;
	double requested_normal_acceleration_reference_g = 1.0;
	double effective_normal_acceleration_reference_g = 1.0;
	double normal_acceleration_command_decrement_g = 0.0;
	double requested_pitch_rate_command_rad_s = 0.0;
	double effective_pitch_rate_command_rad_s = 0.0;
	double angle_of_attack_blend_0_1 = 0.0;
	double angle_of_attack_maximum_normal_acceleration_g = 1.0;
	double normal_acceleration_error_g = 0.0;
	double pitch_rate_error_rad_s = 0.0;
	double pitch_rate_washout_feedback_effort = 0.0;
	double angle_of_attack_stability_feedback_effort = 0.0;
	double longitudinal_integral_effort = 0.0;
	double unsaturated_pitch_effort = 0.0;
	double limited_pitch_effort = 0.0;
	bool load_factor_limit_active = false;
	bool body_rate_limit_active = false;
	bool anti_windup_active = false;
	bool output_selection_transition_active = false;
	bool actuator_feedback_valid = false;
	bool electronic_command_saturated = false;
	bool actuator_saturated = false;
	bool control_authority_limited = false;
	bool actuator_tracking_consistent = false;
	double maximum_actuator_tracking_error_rad = 0.0;
	FlightControlReferenceSource selected_longitudinal_source = FlightControlReferenceSource::Manual;
	FlightControlReferenceSource selected_lateral_source = FlightControlReferenceSource::Manual;
	FlightControlReferenceSource selected_directional_source = FlightControlReferenceSource::Manual;
	FlightControlVerticalReferenceType selected_vertical_reference_type = FlightControlVerticalReferenceType::None;
	double selected_normal_acceleration_reference_g = 0.0;
	double selected_pitch_rate_command_rad_s = 0.0;
	double selected_pitch_attitude_reference_rad = 0.0;
	double selected_vertical_speed_reference_ft_s = 0.0;
	double selected_roll_rate_reference_rad_s = 0.0;
	double selected_bank_angle_reference_rad = 0.0;
	double selected_sideslip_reference_rad = 0.0;
	double selected_yaw_rate_feedforward_rad_s = 0.0;
	double normal_acceleration_reference_g = 1.0;
	double pitch_rate_command_rad_s = 0.0;
	double roll_rate_reference_rad_s = 0.0;
	double sideslip_reference_rad = 0.0;
	double yaw_rate_feedforward_rad_s = 0.0;
	double symmetric_stabilator_demand_rad = 0.0;
	double differential_flaperon_demand_rad = 0.0;
	double rudder_demand_rad = 0.0;
	FlightControlConstraintReason constraint_reason = FlightControlConstraintReason::None;
	bool vertical_constrained = false;
	bool lateral_constrained = false;
};

struct AutomaticFlightControlSnapshot
{
	SnapshotStatus status;
	bool master_engaged = false;
	bool bypass_active = false;
	bool experimental_auto_throttle_available = false;
	bool auto_throttle_engaged = false;
	AutomaticFlightControlVerticalMode vertical_mode = AutomaticFlightControlVerticalMode::Off;
	AutomaticFlightControlLateralMode lateral_mode = AutomaticFlightControlLateralMode::Off;
	double pitch_attitude_reference_rad = 0.0;
	double vertical_speed_reference_ft_s = 0.0;
	double bank_angle_reference_rad = 0.0;
	double throttle_command_normalized = 0.0;
	double target_altitude_ft = 0.0;
	int target_heading_deg = 0;
	double target_speed_mps = 0.0;
	double target_pitch_rad = 0.0;
	FlightControlAuthorityState longitudinal_authority = FlightControlAuthorityState::Manual;
	FlightControlAuthorityState lateral_authority = FlightControlAuthorityState::Manual;
	FlightControlConstraintReason constraint_reason = FlightControlConstraintReason::None;
	FlightControlDegradationReason degradation_reason = FlightControlDegradationReason::None;
	FlightControlDisconnectReason disconnect_reason = FlightControlDisconnectReason::None;
	bool vertical_degraded = false;
	bool lateral_degraded = false;
	AutomaticFlightControlReason autopilot_engage_rejection_reason = AutomaticFlightControlReason::None;
	AutomaticFlightControlReason autopilot_disengage_reason = AutomaticFlightControlReason::None;
	AutomaticFlightControlReason auto_throttle_engage_rejection_reason = AutomaticFlightControlReason::None;
	AutomaticFlightControlReason auto_throttle_disengage_reason = AutomaticFlightControlReason::None;
};

/// @brief MC 對外發布的主保險與操作模式。
struct ModeSnapshot
{
	SnapshotStatus status;
	MasterArmMode master_arm_mode = MasterArmMode::Off;
	MasterMode master_mode = MasterMode::Navigation;
	OverrideMode override_mode = OverrideMode::None;
	OperatingMode operating_mode = OperatingMode::Navigation;
	bool dogfight_mode = false;
};

/// @brief 顯示系統依模式發布的功能對應，供 MC 選擇控制來源。
struct DisplaySnapshot
{
	SnapshotStatus status;
	OperatingMode operating_mode = OperatingMode::Navigation;
	DisplayAssignment left;
	DisplayAssignment right;
	bool hud_designation_available = false;
	DisplayLocation last_format_step = DisplayLocation::None;
	RadarDisplaySnapshot radar;
	InfraredDisplaySnapshot infrared;
};

/// @brief 機載目標指定意圖及雷達回報的追蹤結果。
struct TargetDesignationSnapshot
{
	bool requested = false;
	ObservationStatus radar_observation;
	bool radar_tracking = false;
	double radar_azimuth_rad = 0.0;
	double radar_elevation_rad = 0.0;
	double radar_range_m = 0.0;
};

/// @brief 火控的操作子模式、目標指定與武器操作狀態。
struct FireControlSnapshot
{
	SnapshotStatus status;
	AirToAirSubmode air_to_air_submode = AirToAirSubmode::None;
	bool gun_fire_requested = false;
	bool gun_firing_indication = false;
	bool pickle_requested = false;
	bool missile_uncage_selected = false;
	bool uncage_button_held = false;
	WeaponReleaseState release_state = WeaponReleaseState::NoWeapon; ///< 駕駛選取的解籠狀態。
	TargetDesignationSnapshot target_designation;
};

/// @brief RadarSystem 發布的設備觀測、操作結果與待傳送動作。
struct RadarSnapshot
{
	SnapshotStatus status;
	bool power_requested = false;
	bool power_on = false;
	bool adapter_available = false;
	TargetAcquisitionMode requested_acquisition_mode = TargetAcquisitionMode::None;
	RadarObservation observation;
	RadarSearchMode requested_search_mode = RadarSearchMode::RangeWhileSearch;
	bool spotlight_requested = false;
	RadarSearchMode active_search_mode = RadarSearchMode::RangeWhileSearch;
	RadarScanControl scan;
	bool automatic_acquisition_requested = false;
	std::vector<RadarCommandResult> command_results;
	ExternalActionRequests action_requests;
};

/// @brief SM 的選站要求與轉接層最近確認執行的要求。
struct StationSelectionState
{
	std::optional<int> requested_station;
	std::uint64_t request_revision = 0;
	std::optional<int> acknowledged_station;
	std::uint64_t acknowledged_revision = 0;
	bool awaiting_inventory = false; ///< 選站指令正等待有效庫存。
	std::uint64_t canceled_through_revision = 0; ///< 已取消要求的最高版本。

	/// @brief 回報最新要求是否仍等待相符的執行確認。
	bool pending() const noexcept
	{
		return awaiting_inventory ||
		       (request_revision > canceled_through_revision && request_revision != acknowledged_revision);
	}
};

/// @brief 已確認飛彈選擇的群組總量與分類。
struct SelectedMissileGroup
{
	int count = 0;
	bool count_complete = false;
	bool sidewinder = false;
};

struct StoresSnapshot
{
	SnapshotStatus status;
	StoresInventorySnapshot inventory;
	StationSelectionState selection;
	int air_to_air_missile_count = 0;
	bool air_to_air_missile_count_complete = false;
	double gun_count = 0.0; ///< 最近有效彈量的既有數值介面。
	GunAmmunitionState gun_ammunition;
	IrSeekerObservation ir_seeker; ///< 全域武器介面回報的 IR 觀測。
	IrSeekerControl seeker_control;
	SelectedMissileGroup selected_missile_group;
	SelectedWeaponState selected_weapon;
};

/// @brief Raw cockpit control observations in MC FIFO order, including rejected operation requests.
/// Press sequences retain short pulses across skipped consumer frames; zero means never pressed.
struct MissionControlInputsSnapshot
{
	bool trigger_second_stage_held = false;
	std::uint64_t master_arm_press_sequence = 0;
	std::uint64_t navigation_press_sequence = 0;
	std::uint64_t dogfight_press_sequence = 0;
	std::uint64_t missile_override_press_sequence = 0;
	std::uint64_t missile_uncage_press_sequence = 0;
	std::uint64_t weapon_release_press_sequence = 0;
};

struct CountermeasureSnapshot
{
	SnapshotStatus status;
	std::uint64_t accepted_sequence = 0;
	CountermeasureProgram program = CountermeasureProgram::Forward;
	CountermeasureProgramState state = CountermeasureProgramState::Idle;
	int completed_rounds = 0, remaining_rounds = 0;
	CountermeasureObservation observation;
	std::optional<CountermeasureDispenseRequest> dispense;
};

struct CombatAvionicsSnapshot
{
	SnapshotStatus status;
	ModeSnapshot mode;
	SensorOfInterestSnapshot sensor_of_interest;
	FireControlSnapshot fire_control;
	StoresSnapshot stores;
	MissionControlInputsSnapshot control_inputs;
	ExternalActionRequests action_requests;
};

struct HmcsDisplaySnapshot
{
	SnapshotStatus status;
	bool enabled = false;
	HmcsDisplayMode display_mode = HmcsDisplayMode::Screen;
	double indicated_airspeed_mps = 0.0;
	double altitude_m = 0.0;
	double magnetic_heading_rad = 0.0;
};

struct CockpitSnapshot
{
	SnapshotStatus status;
	double simulation_time_s = 0.0;
	DigitalFlightControlComputerSnapshot digital_flight_control_computer;
	AutomaticFlightControlSnapshot automatic_flight_control;
	bool propulsion_test_thrust_cut_requested = false;
	CombatAvionicsSnapshot combat_avionics;
	RadarSnapshot radar;
	CountermeasureSnapshot countermeasures;
	HmcsDisplaySnapshot hmcs;
	DisplaySnapshot display;
};
}
