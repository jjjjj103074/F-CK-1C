#pragma once

#include "CockpitParameterEndpoint.h"
#include "../../Core/Contracts/FrameContracts.h"
#include "../../include/Cockpit/ccParametersAPI.h"

#include <array>
#include <cstddef>
#include <mutex>

namespace DcsBridge
{
namespace Internal
{
struct CockpitStepInput
{
	Core::CockpitObservation cockpit;
	CockpitParameterEvents events;
};

template <typename TValue> struct CockpitValueResult
{
	TValue value;
	CockpitParameterEvents events;
};

/// @brief 將 DCS 座艙參數轉為核心觀測值，並輸出大氣溫度。
class CockpitBridge final
{
public:
	/// @brief 以 DCS 座艙參數接口建立讀寫端點。
	explicit CockpitBridge(cockpit_param_api api);

	CockpitBridge(const CockpitBridge&) = delete;
	CockpitBridge& operator=(const CockpitBridge&) = delete;

	/// @brief 回傳一次模擬步進使用的座艙觀測值及讀取事件。
	CockpitStepInput read_step_input();
	/// @brief 將大氣溫度由 K 轉為攝氏並寫入座艙，回傳端點事件。
	CockpitParameterEvents export_temperature(double atmosphere_temperature_k);

private:
	enum class Parameter : std::size_t
	{
		Temperature,
		PressureAltitudeAvailable,
		PressureAltitudeM,
		MagneticHeadingAvailable,
		MagneticHeadingRad,
		RadarMode,
		RadarSttAzimuth,
		RadarSttElevation,
		RadarSttRange,
		RadarSttAzimuthStabilized,
		RadarSttElevationStabilized,
		RadarTdcAzimuth,
		RadarTdcRangeScaled,
		RadarGateRangeScaled,
		RadarContact01Azimuth,
		RadarContact01RangeScaled,
		WeaponTargetRange,
		IrDesiredAzimuth,
		IrDesiredElevation,
		IrLock,
		IrTargetAzimuth,
		IrTargetElevation,
		WeaponObservationAvailable,
		WeaponObservationRevision,
		WeaponObservationInvalidReason,
		WeaponObservationAim9Count,
		WeaponObservationSelectedStation,
		WeaponObservationScannedStationCount,
		Count
	};

	struct WeaponStationValues
	{
		bool readable = false;
		bool invalid_numeric = false;
		double available = 0.0;
		double revision = 0.0;
		double invalid_reason = 0.0;
		double aim9_count = 0.0;
		double selected_station = 0.0;
		double scanned_station_count = 0.0;
	};

	using ParameterSlots = std::array<CockpitParameterEndpoint, static_cast<std::size_t>(Parameter::Count)>;

	/// @brief 按 Parameter 索引建立指定方向的座艙參數端點。
	static ParameterSlots make_parameter_slots();
	/// @brief 由參數索引選取端點，回傳數值或讀取診斷。
	CockpitParameterReadResult read_parameter(Parameter parameter);
	/// @brief 讀取氣壓高度可用性及公尺值，回傳以英尺表示的觀測值與事件。
	CockpitValueResult<Core::PressureAltitudeObservation> read_pressure_altitude();
	/// @brief 讀取磁航向可用性及弧度值，回傳規格化為度的觀測值與事件。
	CockpitValueResult<Core::MagneticHeadingObservation> read_magnetic_heading();
	/// @brief 驗證座艙雷達參數並回傳雷達觀測值與讀取事件。
	CockpitValueResult<Core::RadarObservation> read_radar();
	/// @brief 由座艙參數取得模擬紅外線尋標器觀測值與讀取事件。
	CockpitValueResult<Core::IrSeekerObservation> read_ir_seeker();
	/// @brief 讀取並驗證模擬掛載站觀測值，保留端點事件。
	CockpitValueResult<Core::WeaponStationObservation> read_weapon_stations();
	/// @brief 回傳掛載站的原始參數值、數值有效性與讀取事件。
	CockpitValueResult<WeaponStationValues> read_weapon_station_values();
	/// @brief 從掛載站原始回報判斷資料可用性，回傳版本與無效原因。
	static Core::ObservationStatus validate_weapon_station_status(const WeaponStationValues& values);
	/// @brief 將通過狀態與欄位檢查的掛載站參數轉為核心觀測值。
	static Core::WeaponStationObservation build_weapon_station_observation(const WeaponStationValues& values);

	const cockpit_param_api api_;
	ParameterSlots slots_;
	std::uint64_t radar_revision_ = 0;
	std::uint64_t pressure_altitude_revision_ = 0;
	std::uint64_t magnetic_heading_revision_ = 0;
	std::uint64_t ir_seeker_revision_ = 0;
	std::mutex mutex_;
};
}
}
