#include "ParamExporter.h"

#include "EfmEventReporter.h"

namespace DcsBridge
{
namespace Internal
{
ParamExporter::ParamExporter(EfmEventReporter& event_reporter)
    : event_reporter_(event_reporter)
{
}

void ParamExporter::reset()
{
	const std::lock_guard<std::mutex> lock(mutex_);
	availability_history_ = {};
}

void ParamExporter::observe(const Core::FrameOutput& output)
{
	const std::lock_guard<std::mutex> lock(mutex_);
	observe_param_export_availability(availability_history_, output.availability);
}

double ParamExporter::read(unsigned index, const Core::FrameOutput& output)
{
	const std::lock_guard<std::mutex> lock(mutex_);
	// 依既有可用紀錄解析參數，再納入此畫面的資料可用狀態
	const ParamExportResult result = resolve_param(index, output, availability_history_);
	observe_param_export_availability(availability_history_, output.availability);

	// 依解析結果決定是否記錄診斷
	switch (result.status)
	{
	case ParamExportStatus::Value:
	case ParamExportStatus::StartCompatibility:
		return result.value;
	case ParamExportStatus::MissingRuntimeData:
		event_reporter_.log_missing_param_data(index, param_data_category_name(*result.missing_data));
		return result.value;
	case ParamExportStatus::Unknown:
		event_reporter_.log_missing_param(index);
		return result.value;
	}
	event_reporter_.log_missing_param_data(index, "invalid_param_export_status");
	return 0.0;
}
}
}
