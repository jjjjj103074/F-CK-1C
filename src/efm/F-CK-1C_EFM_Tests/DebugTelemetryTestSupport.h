#pragma once

#include "Core/Contracts/Diagnostics/DebugTelemetry.h"

#include <cstdint>
#include <utility>
#include <vector>

namespace Tests
{
/// @brief 接收但不保留測試使用的除錯遙測
class DisabledDebugTelemetry final : public Core::DebugTelemetrySink
{
public:
	/// @brief 建立隔離發布失敗的遙測接收器
	DisabledDebugTelemetry()
	    : DebugTelemetrySink(Core::DebugTelemetryPublishErrorPolicy::IsolateAndReport)
	{
	}

protected:
	/// @brief 以同一識別碼回應所有通道宣告
	Core::DebugTelemetryChannelId declare_channel_impl(Core::DebugTelemetryChannelDescriptor) override
	{
		return kDiscardedChannelId;
	}

	/// @brief 接收並捨棄發布值
	void publish_impl(Core::DebugTelemetryChannelId, Core::DebugSimulationTime, Core::DebugTelemetryValue) override
	{
	}

	/// @brief 接收並捨棄發布錯誤
	void report_publish_failure_impl(const Core::DebugTelemetryPublishFailure&) noexcept override
	{
	}

private:
	static constexpr Core::DebugTelemetryChannelId kDiscardedChannelId = 0;
};

/// @brief 記錄一筆遙測的通道、模擬時間與發布值
struct RecordedDebugTelemetryUpdate
{
	Core::DebugTelemetryChannelId id = 0;
	Core::DebugSimulationTime time = {};
	Core::DebugTelemetryValue value;
};

/// @brief 依順序保存遙測通道與發布值供測試檢查
class RecordingDebugTelemetry final : public Core::DebugTelemetrySink
{
public:
	/// @brief 建立採用發布失敗重新拋出策略的遙測接收器
	RecordingDebugTelemetry()
	    : DebugTelemetrySink(Core::DebugTelemetryPublishErrorPolicy::ReportAndRethrow)
	{
	}

	/// @brief 取得依宣告順序保存的通道描述
	const std::vector<Core::DebugTelemetryChannelDescriptor>& channels() const
	{
		return channels_;
	}

	/// @brief 取得依發布順序保存的遙測值
	const std::vector<RecordedDebugTelemetryUpdate>& updates() const
	{
		return updates_;
	}

protected:
	/// @brief 保存通道描述，以所在位置作為識別碼
	Core::DebugTelemetryChannelId declare_channel_impl(Core::DebugTelemetryChannelDescriptor descriptor) override
	{
		const auto id = static_cast<Core::DebugTelemetryChannelId>(channels_.size());
		channels_.push_back(std::move(descriptor));
		return id;
	}

	/// @brief 保存遙測的通道、模擬時刻與發布值
	void publish_impl(Core::DebugTelemetryChannelId id,
	                  Core::DebugSimulationTime time,
	                  Core::DebugTelemetryValue value) override
	{
		updates_.push_back({ id, time, std::move(value) });
	}

	/// @brief 記錄是否曾發生遙測發布失敗
	void report_publish_failure_impl(const Core::DebugTelemetryPublishFailure&) noexcept override
	{
		publication_failed_ = true;
	}

private:
	std::vector<Core::DebugTelemetryChannelDescriptor> channels_;
	std::vector<RecordedDebugTelemetryUpdate> updates_;
	bool publication_failed_ = false;
};

/// @brief 取得測試共用的不保存資料遙測接收器
inline DisabledDebugTelemetry& disabled_debug_telemetry()
{
	static DisabledDebugTelemetry telemetry;
	return telemetry;
}
}
