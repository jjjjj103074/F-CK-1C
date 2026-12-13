#pragma once

#include "AircraftState.h"
#include "../Contracts/Commands.h"
#include "../Contracts/Events.h"
#include "../Contracts/FrameContracts.h"
#include "../Systems/SystemPipeline.h"
#include "AircraftSimulationFactory.h"
#include "SimulationPipeline.h"
#include "../../Common/Vec3.h"

#include <map>
#include <memory>
#include <cstdint>
#include <vector>

namespace Core
{
namespace Simulation
{
struct ExternalFuelLoad
{
	double fuel_kg = 0.0;
	Common::Vec3 position_body_m;
};

struct FlightFuelLoad
{
	double internal_fuel_kg = 0.0;
	std::map<int, ExternalFuelLoad> external_fuel_by_station;
};

struct SimulationOptions
{
	bool invincible = false;
	bool infinite_fuel = false;
	bool easy_flight = false;
};

struct FlightSetupContext
{
	const StartMode start_mode = StartMode::ColdGround;
	const FlightFuelLoad fuel;
	const SimulationOptions options;
	DebugTelemetrySink& debug_telemetry;
};

struct GameplayState
{
	SimulationOptions options;
};

struct AircraftSimulationDependencies
{
	std::vector<Systems::SystemEntry> system_catalog;
	SimulationModels simulation_models;
};

class AircraftSimulation final
{
public:
	/// @brief 以初始配置及系統、模型集合建立飛行模擬。
	AircraftSimulation(const FlightSetupContext& setup, AircraftSimulationDependencies dependencies);

	/// @brief 組合並回傳啟動完成時的快照。
	FrameOutput initial_output() const;
	/// @brief 以輸入資料推進一幀，回傳系統與模型的整合快照。
	FrameOutput step(const FrameInput& input);
	/// @brief 將指定飛機指令交給系統流程。
	void handle_command(const Command& command);
	/// @brief 讀取系統快照的機內燃油質量（kg）。
	double internal_fuel_kg() const;
	/// @brief 讀取系統快照的外掛燃油質量（kg）。
	double external_fuel_kg() const;
	/// @brief 讀取並回傳目前機內及各掛點的燃油配置。
	FlightFuelLoad fuel_load() const;
	/// @brief 將機內燃油改為指定質量（kg）。
	void set_internal_fuel(double fuel_kg);
	/// @brief 以掛點索引更新該掛點的燃油質量及機體軸位置。
	void set_external_fuel(int station, const ExternalFuelLoad& fuel);
	/// @brief 設定燃油更新是否採用無限燃油。
	void set_infinite_fuel(bool enabled);
	/// @brief 設定模型是否採用簡易飛行計算。
	void set_easy_flight(bool enabled);
	/// @brief 設定損傷事件是否被無敵選項阻止。
	void set_invincible(bool enabled);
	/// @brief 套用指定損傷事件，回傳是否被無敵選項阻止。
	DamageApplyResult apply_damage(const DamageEvent& event);
	/// @brief 將指定維修事件交給系統流程。
	void repair(const RepairEvent& event);

private:
	/// @brief 用系統快照、模型結果及資料可用旗標組合對外輸出。
	FrameOutput make_frame_output(const Systems::AircraftDataSnapshot& aircraft,
	                              const SimulationResult& simulation,
	                              const FrameDataAvailability& availability) const;
	/// @brief 套用飛行選項並將模擬時間與快照序號重設為零。
	void apply_setup(const FlightSetupContext& setup);
	/// @brief 讀取本幀可用的觀測資料並更新飛機狀態。
	void apply_frame_input(const FrameInput& input);
	/// @brief 按有限非負的步長秒數推進模擬時鐘與駕駛艙快照序號。
	void begin_frame(double dt_s);
	/// @brief 將累積模擬時間換成最接近的整數奈秒供排程。
	Systems::SystemScheduledTime scheduled_time() const;

	AircraftState aircraft_state_;
	GameplayState gameplay_;
	Systems::SystemPipeline system_pipeline_;
	SimulationPipeline simulation_pipeline_;
	double simulation_time_s_ = 0.0;
	std::uint64_t cockpit_snapshot_revision_ = 0;
};

/// @brief 回傳建立 F-CK-1C 模擬的工廠，依啟動配置建立系統及模型。
AircraftSimulationFactory make_fck1c_aircraft_simulation_factory();
/// @brief 回傳模擬航艦起飛判斷的參考推力（N）。
double carrier_launch_reference_thrust_n();
}
}
