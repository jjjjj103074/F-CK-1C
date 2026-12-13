#pragma once

#include "DigitalEngineControlModel.h"
#include "EngineConfig.h"
#include "Common/Actuator.h"
#include "Common/Clamp.h"
#include "Common/Table.h"
#include <cstddef>
#include <vector>

namespace Systems
{
inline constexpr double kEngineShutdownAltitudeM = 20000.0;

/// @brief 單台引擎的開關、油門、動力讀值、後燃與尾噴管狀態。
struct EngineChannelState
{
	bool switch_on = false;
	double throttle_input_normalized = 0.0;
	double throttle_output_normalized = 0.0;
	double power_readout_normalized = 0.0;
	double afterburner_ratio_0_1 = 0.0;
	bool afterburner_lit = false;
	double nozzle_aperture_normalized = 0.80;
};

struct EngineSystemState
{
	EngineChannelState left;
	EngineChannelState right;
	double throttle_cmd_left_normalized = 0.0;
	double throttle_cmd_right_normalized = 0.0;
};

struct FirstOrderInput
{
	double target_normalized = 0.0;
	double tau_s = 0.0;
	double dt_s = 0.0;
};

struct NozzleTargetInput
{
	double throttle_input_normalized = 0.0;
	double power_readout_normalized = 0.0;
	double afterburner_ratio_0_1 = 0.0;
	bool engine_on = false;
};

struct EngineStartState
{
	bool engine_on = false;
	double throttle_input_normalized = 0.0;
	double throttle_output_normalized = 0.0;
	double power_readout_normalized = 0.0;
};

struct NozzleUpdateInput
{
	double target_normalized = 0.0;
	double power_readout_normalized = 0.0;
	double afterburner_ratio_0_1 = 0.0;
	bool engine_on = false;
	double dt_s = 0.0;
};

/// @brief 將單台引擎的開關置於指定狀態。
inline void set_engine_switch(EngineChannelState& engine, bool enabled)
{
	engine.switch_on = enabled;
}

/// @brief 將左右發開關置於相同的指定狀態。
inline void set_both_engine_switches(EngineSystemState& engines, bool enabled)
{
	set_engine_switch(engines.left, enabled);
	set_engine_switch(engines.right, enabled);
}

/// @brief 設定左發的開關狀態。
inline void set_left_engine_switch(EngineSystemState& engines, bool enabled)
{
	set_engine_switch(engines.left, enabled);
}

/// @brief 設定右發的開關狀態。
inline void set_right_engine_switch(EngineSystemState& engines, bool enabled)
{
	set_engine_switch(engines.right, enabled);
}

/// @brief 將左右發油門命令限制在 [0, 1] 並寫入各引擎的輸入。
inline void apply_engine_throttle_commands(EngineSystemState& engines,
                                           double left_command_normalized,
                                           double right_command_normalized)
{
	engines.throttle_cmd_left_normalized = Common::limit(left_command_normalized, 0.0, 1.0);
	engines.throttle_cmd_right_normalized = Common::limit(right_command_normalized, 0.0, 1.0);
	engines.left.throttle_input_normalized = engines.throttle_cmd_left_normalized;
	engines.right.throttle_input_normalized = engines.throttle_cmd_right_normalized;
}

/// @brief 依目標值、時間常數與步長計算目前值的一階響應。
inline double engine_first_order(double current, const FirstOrderInput& input)
{
	if (input.tau_s <= 1e-6)
	{
		return input.target_normalized;
	}
	const double k = Common::limit(input.dt_s / (input.tau_s + input.dt_s), 0.0, 1.0);
	return current + (input.target_normalized - current) * k;
}

/// @brief 依單發輸入、後燃設定和步長，更新點燃狀態及後燃比例。
inline void update_afterburner(EngineChannelState& engine, const AfterburnerConfig& afterburner, double dt_s)
{
	// 取得後燃點燃狀態與比例命令
	const DigitalEngineControlAfterburnerCommand command = command_afterburner({ engine.throttle_input_normalized,
	                                                                             engine.throttle_output_normalized,
	                                                                             engine.afterburner_ratio_0_1,
	                                                                             engine.switch_on },
	                                                                           engine.afterburner_lit,
	                                                                           afterburner);

	// 儲存點燃狀態並推進後燃比例
	engine.afterburner_lit = command.lit;
	engine.afterburner_ratio_0_1 =
	    Common::limit(engine_first_order(engine.afterburner_ratio_0_1,
	                                     { command.ratio_target_0_1, command.spool_time_constant_s, dt_s }),
	                  0.0,
	                  1.0);
}

/// @brief 按相同步長與後燃設定更新左右發的後燃狀態。
inline void update_afterburners(EngineSystemState& engines, const EngineConfig& config, double dt_s)
{
	update_afterburner(engines.left, config.afterburner, dt_s);
	update_afterburner(engines.right, config.afterburner, dt_s);
}

/// @brief 依啟動時間及步長推進停機後的動力降幅，將油門輸入限制為零。
inline void update_stopped_engine(EngineChannelState& engine, const EngineConfig& config, double dt_s)
{
	// 讓油門輸出與動力讀值朝零衰減
	engine.throttle_output_normalized = Common::actuator(engine.throttle_output_normalized, { 0.0, -0.01, 0.01 });
	engine.power_readout_normalized =
	    Common::actuator(engine.power_readout_normalized,
	                     { 0.0, -dt_s / (config.start_time_s / 2), dt_s / (config.start_time_s / 2) });

	// 清除停機引擎的油門輸入
	engine.throttle_input_normalized = Common::limit(engine.throttle_input_normalized, 0.0, 0.0);
}

/// @brief 依啟動時間及步長提升動力讀值，限制啟動期間的油門輸入。
inline void update_starting_engine(EngineChannelState& engine, const EngineConfig& config, double dt_s)
{
	// 推進啟動階段的動力讀值
	engine.power_readout_normalized =
	    Common::actuator(engine.power_readout_normalized,
	                     { 0.5, -dt_s / (config.start_time_s / 2), dt_s / (config.start_time_s / 2) });

	// 限制啟動階段的油門輸入
	engine.throttle_input_normalized = Common::limit(engine.throttle_input_normalized, 0.0, 0.1);
}

/// @brief 依模型設定及步長推進運轉中的油門輸出和動力讀值。
inline void update_running_dry_engine(EngineChannelState& engine, const EngineConfig& config, double dt_s)
{
	// 計算乾推力運轉的油門與核心轉速命令
	const DigitalEngineControlDryCommand command =
	    command_dry_engine(engine.throttle_input_normalized, engine.throttle_output_normalized, config);

	// 推進受限的油門輸出
	engine.throttle_output_normalized =
	    engine_first_order(engine.throttle_output_normalized,
	                       { command.throttle_output_target_normalized, command.spool_time_constant_s, dt_s });
	engine.throttle_output_normalized = Common::limit(engine.throttle_output_normalized, 0.1, 1.0);

	// 依核心轉速目標及步長更新動力讀值
	const double core_step_0_1 = dt_s * command.core_speed_rate_0_1_per_s;
	engine.power_readout_normalized =
	    Common::actuator(engine.power_readout_normalized,
	                     { command.core_speed_target_0_1, -core_step_0_1, core_step_0_1 });
}

/// @brief 依單發開關與動力讀值，執行停機、啟動或正常運轉的推進。
inline void update_dry_engine_channel(EngineChannelState& engine, const EngineConfig& config, double dt_s)
{
	// 對關閉的引擎套用停機響應
	if (!engine.switch_on)
	{
		update_stopped_engine(engine, config, dt_s);
	}

	// 提升開機後尚未達運轉門檻的動力讀值
	if (engine.switch_on && engine.power_readout_normalized < 0.5)
	{
		update_starting_engine(engine, config, dt_s);
	}

	// 達運轉門檻後套用乾推力響應
	if (engine.switch_on && engine.power_readout_normalized >= 0.5)
	{
		update_running_dry_engine(engine, config, dt_s);
	}
}

/// @brief 按給定設定和步長推進左右發的乾推力狀態。
inline void update_dry_engine_channels(EngineSystemState& engines, const EngineConfig& config, double dt_s)
{
	update_dry_engine_channel(engines.left, config, dt_s);
	update_dry_engine_channel(engines.right, config, dt_s);
}

/// @brief 將兩台引擎的實際油門輸入限制在 [0, 1]。
inline void clamp_engine_throttle_inputs(EngineSystemState& engines)
{
	engines.left.throttle_input_normalized = Common::limit(engines.left.throttle_input_normalized, 0.0, 1.0);
	engines.right.throttle_input_normalized = Common::limit(engines.right.throttle_input_normalized, 0.0, 1.0);
}

/// @brief 用各引擎的完整度縮放對應動力讀值。
inline void apply_engine_readout_integrity(EngineSystemState& engines,
                                           double left_engine_integrity,
                                           double right_engine_integrity)
{
	engines.left.power_readout_normalized *= left_engine_integrity;
	engines.right.power_readout_normalized *= right_engine_integrity;
}

/// @brief 依機內油量與海平面高度判斷是否觸發停機。
inline bool should_shutdown_engines(double internal_fuel_kg, double altitude_asl_m)
{
	return internal_fuel_kg <= 0.0 || altitude_asl_m > kEngineShutdownAltitudeM;
}

/// @brief 關閉左右發開關及後燃，按步長降低動力讀值。
inline void shutdown_engines(EngineSystemState& engines, double dt_s)
{
	// 解除後燃並關閉兩台引擎
	engines.left.afterburner_ratio_0_1 = 0.0;
	engines.right.afterburner_ratio_0_1 = 0.0;
	engines.left.afterburner_lit = false;
	engines.right.afterburner_lit = false;
	engines.left.switch_on = false;
	engines.right.switch_on = false;

	// 以限速方式降低兩台引擎的動力讀值
	engines.left.power_readout_normalized =
	    Common::actuator(engines.left.power_readout_normalized, { 0.0, -dt_s / 10, dt_s / 10 });
	engines.right.power_readout_normalized =
	    Common::actuator(engines.right.power_readout_normalized, { 0.0, -dt_s / 10, dt_s / 10 });
}

/// @brief 依引擎觀測與後燃設定回傳尾噴管正規化開度目標。
inline double estimate_nozzle_aperture_target(const NozzleTargetInput& input, const AfterburnerConfig& afterburner)
{
	return command_nozzle_aperture({ input.throttle_input_normalized,
	                                 input.power_readout_normalized,
	                                 input.afterburner_ratio_0_1,
	                                 input.engine_on },
	                               afterburner);
}

/// @brief 以指定開機狀態、油門及動力讀值初始化單發，依設定推得尾噴管開度。
inline void configure_engine_start_channel(EngineChannelState& engine,
                                           const EngineStartState& start,
                                           const AfterburnerConfig& afterburner)
{
	// 套用啟動模式的開關、油門及動力資料
	engine.switch_on = start.engine_on;
	engine.throttle_input_normalized = start.throttle_input_normalized;
	engine.throttle_output_normalized = start.throttle_output_normalized;
	engine.power_readout_normalized = start.power_readout_normalized;

	// 換算與初始動力相符的尾噴管開度
	engine.nozzle_aperture_normalized = estimate_nozzle_aperture_target(
	    { start.throttle_input_normalized, start.power_readout_normalized, 0.0, start.engine_on },
	    afterburner);
}

/// @brief 以關閉、無油門及零動力初始化兩台引擎與尾噴管。
inline void configure_cold_start_engines(EngineSystemState& engines, const EngineConfig& config)
{
	configure_engine_start_channel(engines.left, { false, 0.0, 0.0, 0.0 }, config.afterburner);
	configure_engine_start_channel(engines.right, { false, 0.0, 0.0, 0.0 }, config.afterburner);
}

/// @brief 以開機、零油門輸入及半量動力初始化地面熱啟動狀態。
inline void configure_hot_ground_start_engines(EngineSystemState& engines, const EngineConfig& config)
{
	configure_engine_start_channel(engines.left, { true, 0.0, 0.5, 0.5 }, config.afterburner);
	configure_engine_start_channel(engines.right, { true, 0.0, 0.5, 0.5 }, config.afterburner);
}

/// @brief 以開機及半量油門、動力初始化空中熱啟動狀態。
inline void configure_hot_air_start_engines(EngineSystemState& engines, const EngineConfig& config)
{
	configure_engine_start_channel(engines.left, { true, 0.5, 0.5, 0.5 }, config.afterburner);
	configure_engine_start_channel(engines.right, { true, 0.5, 0.5, 0.5 }, config.afterburner);
}

/// @brief 清除油門命令及後燃比例，將尾噴管開度恢復為預設值。
inline void reset_engine_release_state(EngineSystemState& engines)
{
	// 清除左右發油門命令與後燃比例
	engines.throttle_cmd_left_normalized = 0.0;
	engines.throttle_cmd_right_normalized = 0.0;
	engines.left.afterburner_ratio_0_1 = 0.0;
	engines.right.afterburner_ratio_0_1 = 0.0;

	// 恢復尾噴管的預設開度
	engines.left.nozzle_aperture_normalized = 0.80;
	engines.right.nozzle_aperture_normalized = 0.80;
}

/// @brief 依目前開度、開度目標、動力與步長限速更新尾噴管開度。
inline double update_nozzle_aperture(double current, const NozzleUpdateInput& input)
{
	// 依動力、後燃與開閉方向選擇速度
	double aperture_rate = 0.50;

	if (!input.engine_on || input.power_readout_normalized < 0.50)
	{
		aperture_rate = 0.40;
	}
	else if (input.afterburner_ratio_0_1 > 0.0 && input.target_normalized > current)
	{
		aperture_rate = 0.45;
	}
	else if (input.target_normalized < current)
	{
		aperture_rate = 0.35;
	}

	// 將開度變化量限制在步長允許的範圍內
	return Common::actuator(current,
	                        { input.target_normalized, -aperture_rate * input.dt_s, aperture_rate * input.dt_s });
}

/// @brief 依單發動力與後燃設定換算尾噴管目標，再按步長更新實際開度。
inline void update_nozzle_aperture(EngineChannelState& engine, const AfterburnerConfig& afterburner, double dt_s)
{
	// 換算尾噴管開度需求
	const double nozzle_throttle_normalized = engine.throttle_output_normalized * afterburner.detent_normalized;
	const double target = estimate_nozzle_aperture_target(
	    { nozzle_throttle_normalized, engine.power_readout_normalized, engine.afterburner_ratio_0_1, engine.switch_on },
	    afterburner);

	// 依限速更新實際開度
	engine.nozzle_aperture_normalized = update_nozzle_aperture(
	    engine.nozzle_aperture_normalized,
	    { target, engine.power_readout_normalized, engine.afterburner_ratio_0_1, engine.switch_on, dt_s });
}

/// @brief 按給定設定與步長更新左右發尾噴管開度。
inline void update_nozzle_apertures(EngineSystemState& engines, const EngineConfig& config, double dt_s)
{
	update_nozzle_aperture(engines.left, config.afterburner, dt_s);
	update_nozzle_aperture(engines.right, config.afterburner, dt_s);
}
}
