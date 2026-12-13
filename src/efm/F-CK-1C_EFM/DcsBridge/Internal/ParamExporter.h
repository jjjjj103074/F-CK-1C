#pragma once

#include "ParamExport.h"

#include <mutex>

namespace DcsBridge
{
namespace Internal
{
class EfmEventReporter;

/// @brief 依畫面輸出與資料可用紀錄處理 DCS 數值參數查詢。
class ParamExporter final
{
public:
	/// @brief 綁定未知索引或缺漏執行期資料時使用的事件回報器。
	explicit ParamExporter(EfmEventReporter& event_reporter);

	ParamExporter(const ParamExporter&) = delete;
	ParamExporter& operator=(const ParamExporter&) = delete;

	/// @brief 清除各類輸出資料的可用紀錄。
	void reset();
	/// @brief 記錄畫面輸出中曾經可用的資料類別。
	void observe(const Core::FrameOutput& output);
	/// @brief 以 DCS 參數索引查詢畫面輸出，記錄缺漏狀態並回傳輸出解析結果。
	double read(unsigned index, const Core::FrameOutput& output);

private:
	EfmEventReporter& event_reporter_;
	std::mutex mutex_;
	ParamExportAvailabilityHistory availability_history_;
};
}
}
