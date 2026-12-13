#pragma once

#include "EventLog.h"
#include "LogFileLifecycle.h"
#include "../../Core/Contracts/FrameContracts.h"

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace DcsBridge
{
namespace Internal
{
inline constexpr std::size_t kStateCsvRowCapacity = 8192;

/// @brief 可覆寫信箱中的畫面輸出，包含發佈版本、飛行識別及飛行內序號。
struct TelemetryRecord
{
	std::uint64_t publish_version = 0;
	std::uint64_t flight_id = 0;
	std::uint64_t sequence = 0;
	Core::FrameOutput output;
};

/// @brief 等待結束時取出的待處理畫面與停止狀態。
struct MailboxRead
{
	std::optional<TelemetryRecord> record;
	bool stopping = false;
};

/// @brief 執行緒安全的單筆畫面信箱，新畫面覆寫尚未取出的資料。
class LatestTelemetryMailbox final
{
public:
	/// @brief 以指定飛行和序號發佈畫面，分配版本並喚醒等候者。
	void publish(std::uint64_t flight_id, std::uint64_t sequence, const Core::FrameOutput& output);
	/// @brief 立即取出待處理畫面並清空信箱，無畫面時回傳空值。
	std::optional<TelemetryRecord> take_latest();
	/// @brief 等待畫面、停止或指定期限，取出畫面並回傳停止狀態。
	MailboxRead wait_until(const std::chrono::steady_clock::time_point& deadline);
	/// @brief 標記信箱停止並喚醒等候者。
	void stop();

private:
	std::mutex mutex_;
	std::condition_variable condition_;
	std::optional<TelemetryRecord> pending_;
	std::uint64_t next_publish_version_ = 1;
	bool stopping_ = false;
};

/// @brief CSV 列的固定容量緩衝區、有效長度與格式化狀態。
struct FormattedStateCsvRow
{
	std::array<char, kStateCsvRowCapacity> data = {};
	std::size_t size = 0;
	bool valid = false;
};

/// @brief 回傳固定的狀態 CSV 欄名列，含換行。
const char* state_csv_header();
/// @brief 回傳狀態 CSV 欄名列的位元組數，包含換行。
std::size_t state_csv_header_size();
/// @brief 依欄位順序將單筆畫面轉為 CSV 列，以連字號表示缺漏資料，容量不足時標記無效。
FormattedStateCsvRow format_state_csv_row(const TelemetryRecord& record);

/// @brief 以背景執行緒寫入 DCS 畫面狀態 CSV，只保留最新待寫畫面。
class StateCsvWriter final
{
public:
	/// @brief 準備模組根目錄下的狀態 CSV 並啟動寫入執行緒，失敗時寫入事件記錄。
	StateCsvWriter(const char* module_root, EventLog& event_log);
	/// @brief 停止寫入執行緒，處理待寫畫面並關閉檔案。
	~StateCsvWriter();

	StateCsvWriter(const StateCsvWriter&) = delete;
	StateCsvWriter& operator=(const StateCsvWriter&) = delete;

	/// @brief 建立新的飛行識別，發佈序號為零的初始畫面。
	void publish_start(const Core::FrameOutput& output);
	/// @brief 遞增目前飛行的序號並發佈畫面。
	void publish_step(const Core::FrameOutput& output);
	/// @brief 查詢狀態 CSV 是否可寫入。
	bool is_ready() const;
	/// @brief 取得最近的寫入錯誤碼，成功重開檔案後歸零。
	int last_error_code() const;

private:
	/// @brief 狀態 CSV 錯誤的操作、系統錯誤碼及飛行資訊。
	struct Failure
	{
		const char* operation;
		int error_code;
		std::optional<double> simulation_time_s;
		std::uint64_t flight_id;
	};

	/// @brief 輪替舊檔並建立本次執行的狀態 CSV，寫入欄名後標記可寫入。
	void initialize_execution_file();
	/// @brief 啟動背景寫入執行緒，啟動失敗時記錄錯誤並關檔。
	void start_worker();
	/// @brief 讀取最新畫面並定期清空寫入緩衝區，停止時完成待寫資料。
	void worker_loop();
	/// @brief 將畫面寫為一列，僅在飛行尚未因寫入錯誤停用時嘗試開檔。
	void process_record(const TelemetryRecord& record);
	/// @brief 以指定畫面提供飛行診斷資訊並重開輸出檔，失敗時回傳空指標。
	FILE* retry_file(const TelemetryRecord& record);
	/// @brief 寫入並清空欄名列的緩衝區，成功時回傳 true。
	bool write_header();
	/// @brief 在期限到達或指定強制寫入時清空緩衝區，失敗時停用目前飛行的寫入。
	void flush_if_due(bool force);
	/// @brief 停用指定飛行的後續寫入，關檔並記錄失敗原因。
	void fail_current_flight(const Failure& failure);
	/// @brief 儲存錯誤碼並將失敗操作、路徑及可用的模擬時間寫入事件記錄。
	void report_error(const Failure& failure);
	/// @brief 關閉輸出檔案並清除檔案指標。
	void close_file();

	EventLog& event_log_;
	std::string module_root_;
	std::string active_path_;
	LatestTelemetryMailbox mailbox_;
	std::mutex publication_mutex_;
	std::uint64_t current_flight_id_ = 0;
	std::uint64_t next_sequence_ = 0;
	std::thread worker_;
	FILE* file_ = nullptr;
	bool rotation_complete_ = false;
	bool header_written_ = false;
	bool dirty_ = false;
	std::uint64_t failed_flight_id_ = 0;
	TelemetryRecord last_written_record_;
	std::chrono::steady_clock::time_point last_flush_time_;
	std::atomic<bool> ready_ = false;
	std::atomic<int> last_error_code_ = 0;
};
}
}
