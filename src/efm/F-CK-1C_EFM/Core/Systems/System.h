#pragma once

#include "../Contracts/Commands.h"
#include "../Contracts/AircraftData.h"
#include "../Contracts/Diagnostics/DebugTelemetry.h"
#include "../Contracts/Events.h"

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Core
{
namespace Systems
{
class AircraftDataView;
class SystemResult;
class SystemSetup;

using SystemScheduledTime = DebugSimulationTime;

/// @brief 單次系統更新的排定模擬時間及固定步長。
struct SystemStepContext
{
	SystemScheduledTime scheduled_time = {};
	double dt_s = 0.0;
};

/// @brief 處理同步指令或事件時的模擬時間。
struct SystemActionContext
{
	SystemScheduledTime simulation_time = {};
};

/// @brief 飛行實例的機內燃油及各外掛油箱資料。
struct FlightFuelState
{
	double internal_fuel_kg = 0.0;
	std::vector<ExternalFuelInput> external_fuel;
};

/// @brief 建立飛行實例時的啟動模式、油量、油門及除錯遙測。
struct FlightSetupContext
{
	const StartMode start_mode;
	const FlightFuelState fuel;
	const ThrottleLeverSignal initial_throttle_levers;
	DebugTelemetrySink& debug_telemetry;
};

class System
{
public:
	virtual ~System() = default;

	/// @brief 由系統透過設定介面宣告固定更新週期、資料依賴與事件處理。
	virtual void setup(SystemSetup& setup) = 0;
	/// @brief 使用排定時間、步長與唯讀飛機快照推進一次系統，將結果寫至發布介面。
	virtual void step(const SystemStepContext& context, const AircraftDataView& aircraft, SystemResult& result) = 0;
};

using SystemFactory = std::function<std::unique_ptr<System>(const FlightSetupContext&)>;

struct SystemEntry
{
	std::string id; // Pipeline 識別系統、檢查重複及標示錯誤時使用。
	SystemFactory factory; // 建立每架飛機實例時才呼叫的工廠。
};
}
}
