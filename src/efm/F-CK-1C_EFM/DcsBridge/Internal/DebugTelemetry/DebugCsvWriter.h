#pragma once

#include "DebugTelemetryHub.h"
#include "DebugTelemetryStatus.h"
#include "../EventLog.h"
#include "../LogFileLifecycle.h"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace DcsBridge
{
namespace Internal
{
/// @brief 同一飛行的待寫入除錯遙測樣本批次。
struct DebugSampleBatch
{
	std::uint64_t flight_id = 0;
	std::vector<Core::DebugTelemetrySample> samples;
};

/// @brief 信箱等候結果，包含取出的批次、最近清空寫入緩衝區的請求編號與停止狀態。
struct DebugMailboxRead
{
	std::optional<DebugSampleBatch> batch;
	std::uint64_t flush_request = 0;
	bool stopping = false;
};

/// @brief 執行緒安全的單批信箱，新批次覆寫待處理批次，另追蹤寫入緩衝區的清空請求。
class LatestDebugBatchMailbox final
{
public:
	/// @brief 以批次覆寫信箱中的待寫資料並喚醒等候者。
	void publish(DebugSampleBatch batch);
	/// @brief 等待批次、清空寫入緩衝區的請求、停止或期限，取出批次並回傳同步狀態。
	DebugMailboxRead wait_until(const std::chrono::steady_clock::time_point& deadline);
	/// @brief 登記清空寫入緩衝區的請求，喚醒等候者並回傳請求編號。
	std::uint64_t request_flush();
	/// @brief 等待指定清空請求完成或信箱停止。
	void wait_for_flush(std::uint64_t request);
	/// @brief 更新最近完成的清空請求編號並喚醒等候者。
	void complete_flush(std::uint64_t request);
	/// @brief 標記信箱停止並喚醒所有等候者。
	void stop();

private:
	std::mutex mutex_;
	std::condition_variable condition_;
	std::optional<DebugSampleBatch> pending_;
	std::uint64_t requested_flush_ = 0;
	std::uint64_t completed_flush_ = 0;
	bool stopping_ = false;
};

/// @brief 依通道定義順序產生含序號、模擬時間及通道名稱的 CSV 欄名列。
std::string format_debug_csv_header(const std::vector<Core::DebugTelemetryChannelDescriptor>& schema);
/// @brief 將單筆樣本轉為含序號、秒數與通道值的 CSV 列，缺值填連字號。
std::string format_debug_csv_row(const Core::DebugTelemetrySample& sample);
/// @brief 將非負有限秒數四捨五入至整數奈秒，無效或超出範圍時拋出例外。
Core::DebugSimulationTime debug_time_from_seconds(double simulation_time_s);

/// @brief 從遙測中心取得取樣批次，以背景執行緒寫入除錯 CSV。
class DebugCsvWriter final
{
public:
	/// @brief 記住模組根目錄、事件記錄及取樣來源，檔案於發佈飛行起始資料時準備。
	DebugCsvWriter(const char* module_root, EventLog& event_log, DebugTelemetryHub& hub);
	/// @brief 停止背景寫入並關閉除錯 CSV。
	~DebugCsvWriter();

	DebugCsvWriter(const DebugCsvWriter&) = delete;
	DebugCsvWriter& operator=(const DebugCsvWriter&) = delete;

	/// @brief 建立飛行識別並固定通道欄位數，輸出就緒時發佈指定模擬時間以前的樣本。
	void publish_start(double simulation_time_s);
	/// @brief 回報取樣錯誤，已建立欄位時發佈截至指定模擬時間的樣本。
	void publish_step(double simulation_time_s);
	/// @brief 發佈截至飛行結束時間的樣本，有寫入執行緒時等待處理清空寫入緩衝區的請求。
	void release_flight(double simulation_time_s);
	/// @brief 取得可寫入狀態、最近的錯誤碼與失敗操作名稱。
	DebugCsvStatus status() const;
	/// @brief 查詢除錯 CSV 是否可寫入。
	bool is_ready() const;

private:
	/// @brief 可能失敗的除錯 CSV 操作。
	enum class Operation
	{
		None,
		LogFileLifecycle,
		Open,
		WriteHeader,
		StartWorker,
		FormatRow,
		WriteRow,
		Flush
	};

	/// @brief 除錯 CSV 錯誤的操作、錯誤碼及飛行診斷資訊。
	struct Failure
	{
		Operation operation = Operation::None;
		int error_code = 0;
		std::optional<double> simulation_time_s;
		std::uint64_t flight_id = 0;
		const char* detail = nullptr;
		LogFileOperation lifecycle_operation = LogFileOperation::None;
	};
	/// @brief 對外回報的可寫入狀態與最近失敗資訊。
	struct StatusState
	{
		bool ready = false;
		int error_code = 0;
		Operation failed_operation = Operation::None;
		LogFileOperation lifecycle_operation = LogFileOperation::None;
	};

	/// @brief 準備輸出檔、寫入欄名並啟動執行緒，可用時回傳 true。
	bool ensure_initialized();
	/// @brief 輪替舊檔並保存作用中的輸出路徑，失敗時記錄錯誤。
	bool prepare_file();
	/// @brief 依欄名寫入狀態建立或續寫檔案，失敗時記錄錯誤。
	bool open_file();
	/// @brief 必要時寫入並清空通道欄名的緩衝區，失敗時記錄錯誤。
	bool write_header();
	/// @brief 啟動寫入執行緒，無法啟動時記錄錯誤並關檔。
	void start_worker();
	/// @brief 處理信箱批次及緩衝區清空請求，信箱停止時完成待處理事項後結束。
	void worker_loop();
	/// @brief 逐列寫入批次，已停用的飛行直接略過。
	void process_batch(const DebugSampleBatch& batch);
	/// @brief 為指定批次重新準備輸出檔，失敗時標記該飛行停止寫入。
	bool retry_file(const DebugSampleBatch& batch);
	/// @brief 驗證通道數並寫入單筆樣本，失敗時停用指定飛行的輸出。
	void write_sample(const Core::DebugTelemetrySample& sample, std::uint64_t flight_id);
	/// @brief 到期或強制時清空寫入緩衝區，失敗時停用最後一筆所屬飛行的寫入。
	void flush_if_due(bool force);
	/// @brief 停用指定飛行的寫入，關閉檔案並記錄錯誤。
	void fail_current_flight(const Failure& failure);
	/// @brief 更新檔案狀態並將失敗操作與診斷資訊寫入事件記錄。
	void report_error(const Failure& failure);
	/// @brief 將尚未回報的最新遙測發佈錯誤寫入事件記錄。
	void report_hub_failure();
	/// @brief 清除錯誤狀態並標記檔案可寫入。
	void mark_ready();
	/// @brief 關閉輸出檔案並清除檔案指標。
	void close_file();
	/// @brief 擷取截至指定模擬秒數的樣本，有資料時移入信箱。
	void sample_and_publish(double simulation_time_s);
	/// @brief 取得寫入操作的事件名稱，檔案輪替錯誤需提供實際失敗的操作。
	static const char* operation_name(Operation operation, LogFileOperation lifecycle_operation);

	EventLog& event_log_;
	DebugTelemetryHub& hub_;
	std::string module_root_;
	std::string active_path_;
	std::vector<Core::DebugTelemetryChannelDescriptor> schema_;
	LatestDebugBatchMailbox mailbox_;
	std::mutex publication_mutex_;
	std::uint64_t current_flight_id_ = 0;
	std::thread worker_;
	FILE* file_ = nullptr;
	bool rotation_complete_ = false;
	bool header_written_ = false;
	bool dirty_ = false;
	std::uint64_t failed_flight_id_ = 0;
	std::uint64_t last_written_flight_id_ = 0;
	std::uint64_t last_hub_failure_sequence_ = 0;
	Core::DebugTelemetrySample last_written_sample_;
	std::chrono::steady_clock::time_point last_flush_time_;
	mutable std::mutex status_mutex_;
	StatusState status_;
};
}
}
