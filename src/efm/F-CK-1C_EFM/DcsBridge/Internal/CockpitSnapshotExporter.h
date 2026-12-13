#pragma once

#include "CockpitParameterEndpoint.h"
#include "../../Core/Contracts/CockpitContracts.h"
#include "../../include/Cockpit/ccParametersAPI.h"

#include <array>
#include <cstddef>
#include <mutex>

namespace DcsBridge
{
namespace Internal
{
/// @brief 把核心輸出的座艙快照轉為 DCS 座艙參數。
class CockpitSnapshotExporter final
{
public:
	/// @brief 以指定的座艙接口建立快照欄位的寫入端點。
	explicit CockpitSnapshotExporter(cockpit_param_api api);

	CockpitSnapshotExporter(const CockpitSnapshotExporter&) = delete;
	CockpitSnapshotExporter& operator=(const CockpitSnapshotExporter&) = delete;

	/// @brief 清除各快照端點的可用狀態與錯誤原因。
	void reset();
	/// @brief 將核心座艙快照寫入 DCS，回傳所有端點事件。
	CockpitParameterEvents export_snapshot(const Core::CockpitSnapshot& snapshot);

private:
	enum class Parameter : std::size_t
	{
		Available,
		Revision,
		TimeS,
		MaxPowerSwitch,
		ApMasterEngaged,
		ApVerticalMode,
		ApLateralMode,
		ApAutoThrottleEngaged,
		ApPitchAttitudeReference,
		ApVerticalSpeedReference,
		ApBankAngleReference,
		ApThrottleCommand,
		ApBypassActive,
		ApTargetAltitudeFt,
		ApTargetHeadingDeg,
		ApTargetSpeedKts,
		ApTargetPitchDeg,
		ApEngageRejectionReason,
		ApDisengageReason,
		ApAutoThrottleEngageRejectionReason,
		ApAutoThrottleDisengageReason,
		Count
	};

	/// @brief 寫入自動飛控快照欄位與目標值並彙整端點事件。
	CockpitParameterEvents export_automatic_flight_control(const Core::AutomaticFlightControlSnapshot& snapshot);
	/// @brief 將數值寫入指定參數端點，回傳可能產生的事件。
	CockpitParameterEvents write_parameter(Parameter parameter, double value);
	const cockpit_param_api api_;
	std::array<CockpitParameterEndpoint, static_cast<std::size_t>(Parameter::Count)> slots_;
	std::mutex mutex_;
};
}
}
