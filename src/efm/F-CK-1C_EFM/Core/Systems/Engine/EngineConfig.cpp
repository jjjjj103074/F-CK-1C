#include "EngineConfig.h"

#include "../../../Common/ConfigValidation.h"

#include <stdexcept>

namespace
{
/// @brief 建立引擎模型使用的預設時間、動力表及耗油參數。
Core::Systems::EngineConfig make_fck1c_config()
{
	// 設定啟動與油門響應時間
	Core::Systems::EngineConfig config;
	config.start_time_s = 60.0;
	config.spool_up_tau_s = 2.5;
	config.spool_down_tau_s = 4.0;

	// 設定油門與動力的對照表
	config.throttle_input_table_normalized = { 0.0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0 };
	config.power_table_normalized = { 0.0, 0.01, 0.02, 0.06, 0.08, 0.1, 0.3, 0.5, 0.7, 0.9, 1.0 };

	// 設定基準耗油率
	config.fuel_consumption_rate_kg_s = 0.37;
	return config;
}

/// @brief 檢查啟動時間及油門時間常數是否為正。
bool valid_engine_timing(const Core::Systems::EngineConfig& config)
{
	return config.start_time_s > 0.0 && config.spool_up_tau_s > 0.0 && config.spool_down_tau_s > 0.0;
}

/// @brief 檢查油門表嚴格遞增且動力表格數相同、元素有限。
bool valid_engine_tables(const Core::Systems::EngineConfig& config)
{
	return Common::finite_strictly_increasing(config.throttle_input_table_normalized) &&
	       config.power_table_normalized.size() == config.throttle_input_table_normalized.size() &&
	       Common::all_finite(config.power_table_normalized);
}

/// @brief 檢查後燃門檻、燃油倍率及轉速參數的有效範圍。
bool valid_afterburner_range(const ::Systems::AfterburnerConfig& config)
{
	return config.detent_normalized > 0.0 && config.detent_normalized < 1.0 && config.fuel_factor > 0.0 &&
	       config.core_rpm_0_1 >= 0.0 && config.core_rpm_0_1 <= 1.0 &&
	       config.light_throttle_output_min_normalized >= 0.0 && config.light_throttle_output_min_normalized <= 1.0;
}

/// @brief 檢查後燃響應及轉速下降的時間參數是否為正。
bool valid_afterburner_timing(const ::Systems::AfterburnerConfig& config)
{
	return config.core_drop_time_s > 0.0 && config.spool_in_tau_s > 0.0 && config.spool_out_tau_s > 0.0;
}
}

namespace Core
{
namespace Systems
{
void validate_engine_config(const EngineConfig& config)
{
	// 檢查設定中的純量是否有限
	const ::Systems::AfterburnerConfig& afterburner = config.afterburner;
	const bool finite_scalars = Common::all_finite({ config.start_time_s,
	                                                 config.spool_up_tau_s,
	                                                 config.spool_down_tau_s,
	                                                 config.fuel_consumption_rate_kg_s,
	                                                 afterburner.detent_normalized,
	                                                 afterburner.fuel_factor,
	                                                 afterburner.core_rpm_0_1,
	                                                 afterburner.core_drop_time_s,
	                                                 afterburner.spool_in_tau_s,
	                                                 afterburner.spool_out_tau_s,
	                                                 afterburner.light_throttle_output_min_normalized });

	// 驗證時間、動力表、後燃及耗油參數
	const bool valid_afterburner = valid_afterburner_range(afterburner) && valid_afterburner_timing(afterburner);
	if (!finite_scalars || !valid_engine_timing(config) || !valid_engine_tables(config) || !valid_afterburner ||
	    config.fuel_consumption_rate_kg_s < 0.0)
	{
		throw std::invalid_argument("EngineConfig requires valid timing, schedules, and fuel values.");
	}
}

const EngineConfig& fck1c_engine_config()
{
	static const EngineConfig config = make_fck1c_config();
	return config;
}
}
}
