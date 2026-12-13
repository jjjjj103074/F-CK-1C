#pragma once

#include <cstdio>
#include <cstdint>
#include <mutex>
#include <optional>
#include <vector>

namespace DcsBridge
{
namespace Internal
{
enum class EventLevel
{
	Info,
	Warning,
	Error
};

enum class CountedWarningKind
{
	UnknownCommand,
	UnknownParam
};

struct EventRecord
{
	EventLevel level = EventLevel::Info;
	std::optional<double> simulation_time_s;
	const char* message = nullptr;
};

struct CountedWarningEvent
{
	CountedWarningKind kind = CountedWarningKind::UnknownCommand;
	std::int64_t id = 0;
	std::optional<double> simulation_time_s;
	const char* first_message = nullptr;
};

/// @brief 將 EFM 事件寫入日誌，並依航次累計重複警告。
class EventLog final
{
public:
	/// @brief 在模組根目錄的 log 子目錄輪替並開啟事件日誌。
	explicit EventLog(const char* module_root);
	/// @brief 在持有日誌鎖時關閉已開啟的事件日誌。
	~EventLog();

	EventLog(const EventLog&) = delete;
	EventLog& operator=(const EventLog&) = delete;

	/// @brief 在日誌鎖內寫入並刷新一筆事件，成功時回傳 true。
	bool write(const EventRecord& record);
	/// @brief 累計指定種類與識別碼的警告，僅寫入首次訊息。
	bool write_counted_warning(const CountedWarningEvent& event);
	/// @brief 寫出各類警告的航次彙總並清除計數；所有彙總成功時回傳 true。
	bool release_flight(const std::optional<double>& simulation_time_s);
	/// @brief 回傳事件日誌是否已開啟。
	bool is_open() const;
	/// @brief 回傳最近記錄的事件日誌錯誤碼。
	int last_error_code() const;

private:
	struct WarningCounter
	{
		CountedWarningKind kind;
		std::int64_t id;
		std::uint64_t count;
	};

	/// @brief 輪替模組日誌並嘗試開啟新檔；失敗時保存操作錯誤。
	bool initialize(const char* module_root);
	/// @brief 將單筆事件格式化到指定容量的緩衝區；訊息缺失或截斷時回傳 false。
	bool format_line(const EventRecord& record, char* output, size_t capacity) const;
	/// @brief 在呼叫端已持有鎖時格式化、寫入並刷新一筆事件。
	bool write_unlocked(const EventRecord& record);
	/// @brief 將單個警告計數格式化為事件並寫入指定航次的最終時間。
	bool write_summary(const WarningCounter& counter, const std::optional<double>& simulation_time_s);
	/// @brief 找出種類與識別碼相符的警告計數；無對應項目時回傳空指標。
	WarningCounter* find_counter(CountedWarningKind kind, std::int64_t id);
	/// @brief 保存最近的日誌錯誤碼。
	void set_error(int error_code);

	mutable std::mutex mutex_;
	FILE* file_ = nullptr;
	int last_error_code_ = 0;
	std::vector<WarningCounter> warning_counters_;
};
}
}
