#pragma once

#include "Contracts/Commands.h"
#include "Contracts/Diagnostics/DebugTelemetry.h"
#include "Contracts/Events.h"
#include "Contracts/FrameContracts.h"
#include "Simulation/AircraftSimulationFactory.h"

#include <memory>

namespace Core
{
namespace Simulation
{
class AircraftSimulation;
}

class Fck1cEfm
{
public:
	/// @brief 建立以預設模擬工廠運作的核心，使用指定的除錯遙測接收器。
	explicit Fck1cEfm(DebugTelemetrySink& debug_telemetry);
	/// @brief 以指定模擬工廠及除錯遙測接收器建立核心。
	explicit Fck1cEfm(Simulation::AircraftSimulationFactory simulation_factory, DebugTelemetrySink& debug_telemetry);
	/// @brief 釋放飛行模擬及待用的飛行設定。
	~Fck1cEfm();

	Fck1cEfm(const Fck1cEfm&) = delete;
	Fck1cEfm& operator=(const Fck1cEfm&) = delete;

	/// @brief 依起始模式建立飛行模擬並回傳起始快照。
	FrameOutput start(StartMode mode);
	/// @brief 以飛行輸入推進運行中的模擬並回傳快照。
	FrameOutput step(const FrameInput& input);
	/// @brief 回傳模擬中或起飛前配置的機內燃油質量（kg）。
	double internal_fuel_kg() const;
	/// @brief 回傳模擬中或起飛前配置的外掛燃油總質量（kg）。
	double external_fuel_kg() const;

	/// @brief 將指定指令交給運行中的飛行模擬。
	void handle_command(const Command& command);
	/// @brief 設定機內燃油質量（kg），同步至有效的飛行模擬。
	void set_internal_fuel(double fuel_kg);
	/// @brief 以掛點、質量及位置更新外掛燃油，非正油量移除該掛點的準備資料。
	void set_external_fuel(const ExternalFuelInput& input);
	/// @brief 接收加油質量（kg），輸入目前未使用。
	void add_refueling_fuel(double fuel_kg);
	/// @brief 設定是否啟用無限燃油，並更新有效的飛行模擬。
	void set_infinite_fuel(bool enabled);
	/// @brief 設定是否啟用簡易飛行，並更新有效的飛行模擬。
	void set_easy_flight(bool enabled);
	/// @brief 設定是否啟用無敵，並更新有效的飛行模擬。
	void set_invincible(bool enabled);
	/// @brief 套用損傷事件並回傳處理狀態，無飛行時回傳準備設定的無敵旗標。
	DamageApplyResult apply_damage(const DamageEvent& event);
	/// @brief 保存飛行中的燃油配置並釋放飛行模擬。
	void release();
	/// @brief 將維修事件交給運行中的飛行模擬。
	void repair(const RepairEvent& event);

private:
	struct FlightPreparation;

	/// @brief 將有效模擬中的燃油配置同步至準備資料。
	void synchronize_preparation();

	const Simulation::AircraftSimulationFactory simulation_factory_;
	DebugTelemetrySink& debug_telemetry_;
	std::unique_ptr<FlightPreparation> preparation_;
	std::unique_ptr<Simulation::AircraftSimulation> simulation_;
};

/// @brief 回傳模擬航艦起飛判斷的參考推力（N）。
double carrier_launch_reference_thrust_n();
}
