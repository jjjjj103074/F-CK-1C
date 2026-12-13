#pragma once

#include "DebugTelemetryHub.h"
#include "DebugTelemetryStatus.h"
#include "../CockpitParameterEndpoint.h"

#include <array>
#include <mutex>
#include <string>

namespace DcsBridge
{
namespace Internal
{
inline constexpr std::size_t kDebugIndicatorColumnCount = 2;
inline constexpr std::size_t kDebugIndicatorBlocksPerColumn = 3;
inline constexpr std::size_t kDebugIndicatorRowsPerBlock = 10;
inline constexpr std::size_t kDebugIndicatorBlockCount = kDebugIndicatorColumnCount * kDebugIndicatorBlocksPerColumn;
inline constexpr std::size_t kDebugIndicatorDataCapacity = kDebugIndicatorBlockCount * kDebugIndicatorRowsPerBlock;
inline constexpr std::size_t kDebugIndicatorStatusIndex = kDebugIndicatorBlockCount;
inline constexpr std::size_t kDebugIndicatorTextParameterCount = kDebugIndicatorBlockCount + 1;

/// @brief 除錯指示器的通道文字區塊及獨立狀態欄。
struct DebugIndicatorPayload
{
	std::array<std::string, kDebugIndicatorBlockCount> blocks;
	std::string status;
};

/// @brief 將最新遙測快照與輸出錯誤轉為 DCS 座艙除錯指示器參數。
class DebugIndicatorExporter final
{
public:
	/// @brief 綁定座艙參數介面、遙測中心及指示器的顯示與文字欄位。
	DebugIndicatorExporter(cockpit_param_api api, const DebugTelemetryHub& hub);

	/// @brief 重設座艙欄位控制並清空及隱藏指示器，回傳參數寫入事件。
	CockpitParameterEvents begin_flight();
	/// @brief 清空及隱藏指示器，回傳參數寫入事件。
	CockpitParameterEvents release_flight();
	/// @brief 切換座艙指示器可見狀態並回傳參數寫入事件。
	CockpitParameterEvents toggle();
	/// @brief 在指示器可見時寫入最新通道值與 CSV 狀態，回傳參數寫入事件。
	CockpitParameterEvents export_latest(const DebugCsvStatus& csv_status);
	/// @brief 查詢已成功套用的可見狀態。
	bool visible() const;

private:
	/// @brief 向座艙寫入可見狀態，寫入失敗時記為隱藏並回傳事件。
	CockpitParameterEvents set_visible(bool value);
	/// @brief 清空資料區塊與狀態欄，可強制略過快取檢查，回傳寫入事件。
	CockpitParameterEvents clear_text(bool force);
	/// @brief 寫入資料區塊及狀態欄，可強制重送，回傳合併的參數寫入事件。
	CockpitParameterEvents write_payload(const DebugIndicatorPayload& payload, bool force);
	/// @brief 寫入指定欄位文字，內容相同時略過，強制寫入時仍送出。
	CockpitParameterEvents write_text(std::size_t index, const std::string& text, bool force);
	/// @brief 將最新快照分配到顯示區塊，彙整遙測狀態、CSV 錯誤及超出容量的提示。
	DebugIndicatorPayload format_latest(const DebugCsvStatus& csv_status) const;
	/// @brief 讓所有文字欄位在下次輸出時重新寫入。
	void invalidate_text_cache();

	const cockpit_param_api api_;
	const DebugTelemetryHub& hub_;
	CockpitParameterEndpoint visible_parameter_;
	std::array<CockpitParameterEndpoint, kDebugIndicatorTextParameterCount> text_parameters_;
	std::array<std::string, kDebugIndicatorTextParameterCount> cached_text_;
	std::array<bool, kDebugIndicatorTextParameterCount> text_cache_valid_ = {};
	mutable std::mutex mutex_;
	bool visible_ = false;
};
}
}
