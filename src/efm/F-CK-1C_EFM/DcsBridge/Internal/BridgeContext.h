#pragma once

#include "CarrierBridge.h"
#include "CockpitBridge.h"
#include "CockpitSnapshotExporter.h"
#include "DebugTelemetry/DebugCsvWriter.h"
#include "DebugTelemetry/DebugIndicatorExporter.h"
#include "DebugTelemetry/DebugTelemetryHub.h"
#include "EfmEventReporter.h"
#include "EventLog.h"
#include "FrameInputCollector.h"
#include "OutputStore.h"
#include "ParamExporter.h"
#include "StateCsvWriter.h"
#include "ModulePaths.h"
#include "../../Core/Fck1cEfm.h"

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>

namespace DcsBridge
{
namespace Internal
{
using CockpitApiProvider = cockpit_param_api (*)();
using CoreFactory = std::function<std::unique_ptr<Core::Fck1cEfm>(Core::DebugTelemetrySink&)>;

struct BridgeContextConfig
{
	ModulePathSource path_source;
	CockpitApiProvider cockpit_api_provider;
	CoreFactory core_factory;
};

/// @brief 持有 EFM 核心及 DCS 回呼交換資料所需的模組服務。
class BridgeContext final
{
public:
	/// @brief 依模組路徑來源、座艙接口供應器與核心工廠建立運行環境。
	explicit BridgeContext(const BridgeContextConfig& config);
	/// @brief 先撤下設定載入診斷回呼，再銷毀其參照的事件日誌。
	~BridgeContext();

	BridgeContext(const BridgeContext&) = delete;
	BridgeContext& operator=(const BridgeContext&) = delete;

	/// @brief 回傳模組根目錄及 FM 設定路徑。
	const ModulePaths& module_paths() const;
	/// @brief 回傳環境持有的事件日誌。
	EventLog& event_log();
	/// @brief 回傳一般飛行狀態的 CSV 寫入器。
	StateCsvWriter& state_csv_writer();
	/// @brief 回傳核心除錯遙測的通道與樣本集線器。
	DebugTelemetryHub& debug_telemetry_hub();
	/// @brief 回傳除錯遙測的 CSV 寫入器。
	DebugCsvWriter& debug_csv_writer();
	/// @brief 回傳座艙除錯顯示輸出器。
	DebugIndicatorExporter& debug_indicator_exporter();
	/// @brief 回傳彙整 DCS 回呼樣本的輸入收集器。
	FrameInputCollector& input_collector();
	/// @brief 回傳保存畫面輸出及待領質量增減的儲存區。
	OutputStore& output_store();
	/// @brief 回傳回呼、參數及生命週期的事件回報器。
	EfmEventReporter& event_reporter();
	/// @brief 回傳 DCS 數值參數的輸出器。
	ParamExporter& param_exporter();
	/// @brief 回傳將核心座艙快照寫入 DCS 參數的輸出器。
	CockpitSnapshotExporter& cockpit_snapshot_exporter();
	/// @brief 回傳在模擬步進處讀寫座艙參數的介面。
	CockpitBridge& cockpit_bridge();
	/// @brief 回傳管理 DCS 彈射事件階段的介面。
	CarrierBridge& carrier_bridge();
	/// @brief 回傳序列化核心操作與飛行生命週期變動的互斥鎖。
	std::mutex& execution_mutex();
	/// @brief 回傳環境持有的核心；直接使用者須遵循執行互斥鎖的約定。
	Core::Fck1cEfm& core();
	/// @brief 依指定模式重建飛行狀態，發布並回傳啟動畫面的輸出。
	Core::FrameOutput start_flight(Core::StartMode mode);

	/// @brief 在執行鎖內呼叫 action。飛行已釋放時不執行，依 context 記錄並回傳 false。
	template <typename Action> bool perform_flight_action(const CallbackContext& context, const Action& action)
	{
		bool released = false;
		{
			const std::lock_guard<std::mutex> lock(execution_mutex_);
			released = output_store_.is_released();
			if (!released)
			{
				action();
			}
		}

		// 離開執行鎖後回報遭拒的回呼
		if (released)
		{
			event_reporter_.log_callback_lifecycle_error(context, "released");
		}
		return !released;
	}

	/// @brief 在執行鎖內將核心傳給 action。飛行已釋放時依 context 回報並回傳 false。
	template <typename Action> bool perform_core_action(const CallbackContext& context, const Action& action)
	{
		return perform_flight_action(context,
		                             [this, &action]()
		                             {
			                             action(*core_);
		                             });
	}

	/// @brief 在執行鎖內將核心傳給準備操作，即使尚無有效飛行輸出仍會執行。
	template <typename Action> void perform_core_preparation(const Action& action)
	{
		const std::lock_guard<std::mutex> lock(execution_mutex_);
		action(*core_);
	}

	/// @brief 在執行鎖內將核心傳給查詢並回傳查詢結果。
	template <typename Query> auto query_core_preparation(const Query& query)
	{
		const std::lock_guard<std::mutex> lock(execution_mutex_);
		return query(*core_);
	}

	/// @brief 在執行鎖內領取最早排入的質量增減；無待領資料時回傳不可用結果。
	Core::MassDeltaResult take_flight_mass_delta();

private:
	ModulePaths module_paths_;
	EventLog event_log_;
	StateCsvWriter state_csv_writer_;
	DebugTelemetryHub debug_telemetry_hub_;
	DebugCsvWriter debug_csv_writer_;
	FrameInputCollector input_collector_;
	OutputStore output_store_;
	EfmEventReporter event_reporter_;
	ParamExporter param_exporter_;
	const cockpit_param_api cockpit_api_;
	DebugIndicatorExporter debug_indicator_exporter_;
	CockpitSnapshotExporter cockpit_snapshot_exporter_;
	CockpitBridge cockpit_bridge_;
	CarrierBridge carrier_bridge_;
	std::mutex execution_mutex_;
	std::unique_ptr<Core::Fck1cEfm> core_;
};

struct BridgeContextEnvironment
{
	CockpitApiProvider cockpit_api_provider;
	CoreFactory core_factory;
	const void* module_address;
};

class BridgeContextOwner final
{
public:
	/// @brief 保存首次建立橋接環境時所需的座艙接口供應器、核心工廠及模組位址。
	explicit BridgeContextOwner(const BridgeContextEnvironment& environment);

	BridgeContextOwner(const BridgeContextOwner&) = delete;
	BridgeContextOwner& operator=(const BridgeContextOwner&) = delete;

	/// @brief 以初始設定路徑延遲建立並發布共用環境，後續回傳同一環境。
	BridgeContext& get(const char* initial_config_path);
	/// @brief 回傳已發布的共用環境；尚未發布時回傳空指標。
	BridgeContext* try_get() const noexcept;

private:
	const CockpitApiProvider cockpit_api_provider_;
	const CoreFactory core_factory_;
	const void* const module_address_;
	std::once_flag initialization_flag_;
	std::unique_ptr<BridgeContext> context_;
	std::atomic<BridgeContext*> published_context_ = nullptr;
};
}
}
