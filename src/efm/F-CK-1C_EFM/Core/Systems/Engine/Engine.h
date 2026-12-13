#pragma once

#include "EngineConfig.h"
#include "EngineModel.h"
#include "../System.h"
#include "../../Contracts/AircraftData.h"
#include "Common/SegmentedIntegrity.h"

namespace Core
{
namespace Systems
{
/// @brief 推進引擎模型所需的步長、油門、機內油量與海平面高度。
struct EngineFrameInput
{
	double dt_s = 0.0;
	ThrottleLeverSignal throttle_levers;
	double internal_fuel_kg = 0.0;
	double altitude_asl_m = 0.0;
};

class Engine final : public System
{
public:
	/// @brief 驗證引擎設定，套用給定啟動模式並建立初始輸出。
	Engine(const EngineConfig& config, StartMode start_mode);

	/// @brief 在系統設定介面登錄引擎的資料交換及事件處理。
	void setup(SystemSetup& setup) override;
	/// @brief 依步進時間與飛機資料更新引擎，在輸出介面發布引擎資料和耗油需求。
	void step(const SystemStepContext& context, const AircraftDataView& aircraft, SystemResult& result) override;

	/// @brief 依步長、油門、油量與高度推進雙發，回傳更新後的引擎資料。
	const EngineData& step(const EngineFrameInput& input);
	/// @brief 依指令識別碼與按壓值切換指定引擎，並更新輸出。
	void handle_command(const Command& command);
	/// @brief 將損傷事件的段完整度套用至指定引擎並更新輸出。
	void apply_damage(const DamageEvent& event);
	/// @brief 收到修復事件時恢復兩台引擎的完整度。
	void repair(const RepairEvent& event);

	/// @brief 取得最近彙整的引擎輸出。
	const EngineData& data() const;
	/// @brief 取得雙發的總耗油需求，流率單位為公斤每秒。
	const FuelDemand& fuel_demand() const;
	/// @brief 取得兩台引擎的模型狀態與油門指令。
	const ::Systems::EngineSystemState& state() const;
	/// @brief 取得左發各段相乘的完整度。
	double left_integrity() const;
	/// @brief 取得右發各段相乘的完整度。
	double right_integrity() const;

private:
	/// @brief 依冷地面、熱地面或熱空中模式設定兩台引擎。
	void configure_start(StartMode start_mode);
	/// @brief 在系統設定介面註冊引擎指令、損傷與修復處理。
	void register_handlers(SystemSetup& setup);
	/// @brief 依模型狀態重算總耗油率並彙整兩台引擎的輸出。
	void refresh_outputs();

	const EngineConfig config_;
	::Systems::EngineSystemState engines_;
	Common::SegmentedIntegrity<kEngineDamageSegmentCount> left_integrity_;
	Common::SegmentedIntegrity<kEngineDamageSegmentCount> right_integrity_;
	EngineData data_;
	FuelDemand fuel_demand_;
	bool thrust_inhibited_ = false;
};

/// @brief 驗證設定並建立擁有設定副本的引擎系統目錄項目。
SystemEntry make_engine_system_entry(const EngineConfig& config);
}
}
