#include "ControlLaws.h"

#include "../../Database/InputOutputData.h"
#include "../../Database/ControlLawData.h"
#include "../../Database/SystemStatusTables.h"

#include <algorithm>
#include <cmath>

namespace
{
using namespace Core::Systems::Dflcc;

/// @brief 在已驗證的操縱曲線上做線性插值，回傳套用增益前的舵面需求。
/// @param configuration 單軸曲線與增益設定。
/// @param input [-1, 1] 內的正規化操縱輸入。
double interpolate_curve(const AxisMappingConfiguration& configuration, double input)
{
	// 查找包含操縱輸入的曲線區間
	for (std::size_t index = 1; index < configuration.curve.size(); ++index)
	{
		const ControlLawCurvePoint& upper = configuration.curve[index];
		if (input <= upper.input_normalized)
		{
			// 線性插值舵面需求
			const ControlLawCurvePoint& lower = configuration.curve[index - 1];
			const double fraction =
			    (input - lower.input_normalized) / (upper.input_normalized - lower.input_normalized);
			return lower.output_normalized + fraction * (upper.output_normalized - lower.output_normalized);
		}
	}

	return configuration.curve.back().output_normalized;
}

/// @brief 以曲線及增益映射單軸操縱輸入，回傳限幅後的正規化舵面需求。
/// @param input 正規化操縱輸入，非有限值按中立處理。
/// @param configuration 單軸曲線與增益設定。
/// @param state 寫入限幅前需求及是否發生限幅。
double map_axis(double input, const AxisMappingConfiguration& configuration, AxisMappingState& state)
{
	// 將輸入限制在曲線範圍內
	const double normalized = std::isfinite(input) ? std::clamp(input, -1.0, 1.0) : 0.0;

	// 記錄套用增益後的舵面需求
	state.demand_before_limit_normalized = configuration.gain * interpolate_curve(configuration, normalized);

	// 限制舵面行程並記錄限幅狀態
	const double demand = std::clamp(state.demand_before_limit_normalized, -1.0, 1.0);
	state.limited = demand != state.demand_before_limit_normalized;
	return demand;
}
}

namespace Core::Systems::Dflcc
{
ControlLaws::ControlLaws(InputOutputData& input_output,
                         ControlLawData& control_law,
                         const SystemStatusTables& system_status)
    : input_output_(input_output),
      control_law_(control_law),
      system_status_(system_status)
{
}

void ControlLaws::step(std::chrono::nanoseconds scheduled_time, double dt_s)
{
	(void)scheduled_time;
	(void)dt_s;

	// 將俯仰、滾轉及偏航映射至對稱平尾、差動襟副翼及方向舵
	const PilotControlSignal& pilot = input_output_.input.pilot_control;
	const DirectMappingConfiguration& configuration = control_law_.configuration.direct_mapping;
	ControlLawState next_state;
	const FlightControlActuatorCommand command = {
		map_axis(pilot.pitch_axis_normalized, configuration.pitch, next_state.direct_mapping.pitch),
		map_axis(pilot.roll_axis_normalized, configuration.roll, next_state.direct_mapping.roll),
		map_axis(pilot.yaw_axis_normalized, configuration.yaw, next_state.direct_mapping.yaw)
	};

	// 儲存同一輪映射的狀態與需求
	control_law_.state = next_state;
	input_output_.output.actuator_command = command;
}
}
