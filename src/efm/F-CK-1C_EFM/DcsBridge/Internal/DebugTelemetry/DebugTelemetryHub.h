#pragma once

#include "../../../Core/Contracts/Diagnostics/DebugTelemetry.h"
#include "DebugTelemetryStatus.h"

#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <vector>

namespace DcsBridge
{
namespace Internal
{
inline constexpr std::uint32_t kDebugCsvSampleRateHz = 64;

/// @brief 收集飛行中的除錯遙測，提供即時快照及固定頻率取樣。
class DebugTelemetryHub final : public Core::DebugTelemetrySink
{
public:
	/// @brief 以指定策略處理遙測發佈錯誤。
	explicit DebugTelemetryHub(Core::DebugTelemetryPublishErrorPolicy error_policy)
	    : DebugTelemetrySink(error_policy)
	{
	}

	/// @brief 重設飛行內的資料與失敗狀態，開放本次飛行宣告通道。
	void begin_flight();
	/// @brief 驗證本次飛行已宣告所有已鎖定通道，封存通道表後允許取樣。
	void seal_schema();
	/// @brief 結束飛行並清除取樣資料，保留鎖定的通道定義。
	void release_flight();

	/// @brief 複製依通道識別碼排列的定義。
	std::vector<Core::DebugTelemetryChannelDescriptor> schema() const;
	/// @brief 回傳通道定義與各通道的最新值，從未發佈的通道值為空。
	Core::DebugTelemetrySnapshot latest_snapshot() const;
	/// @brief 回傳飛行內的發佈失敗次數與首次錯誤。
	DebugTelemetryHubStatus status() const;
	/// @brief 回傳截至目標時間尚未取出的等距樣本。各樣本採用該時刻或更早的最近發布值。
	/// 目標時間須非負且非遞減。
	std::vector<Core::DebugTelemetrySample> sample_through(Core::DebugSimulationTime target_time);

protected:
	/// @brief 在飛行設定階段登記通道定義並回傳識別碼，定義與已鎖定資料不符時拋出例外。
	Core::DebugTelemetryChannelId declare_channel_impl(Core::DebugTelemetryChannelDescriptor descriptor) override;
	/// @brief 以通道識別碼接收指定時間及類型的值，更新即時快照與待取樣佇列。
	void publish_impl(Core::DebugTelemetryChannelId id,
	                  Core::DebugSimulationTime time,
	                  Core::DebugTelemetryValue value) override;
	/// @brief 累計發佈錯誤，保留每次飛行的第一筆錯誤與跨飛行序號。
	void report_publish_failure_impl(const Core::DebugTelemetryPublishFailure& failure) noexcept override;

private:
	/// @brief 尚未套用到樣本的通道值與發佈時間。
	struct TimedUpdate
	{
		Core::DebugTelemetryChannelId id = 0;
		Core::DebugSimulationTime time = {};
		Core::DebugTelemetryValue value;
	};

	/// @brief 以定義序號分配新通道識別碼，通道表鎖定或索引耗盡時拋出例外。
	Core::DebugTelemetryChannelId declare_new_channel(Core::DebugTelemetryChannelDescriptor descriptor);
	/// @brief 比對指定索引的鎖定定義，符合且尚未登記時沿用原識別碼。
	Core::DebugTelemetryChannelId redeclare_channel(std::size_t index,
	                                                const Core::DebugTelemetryChannelDescriptor& descriptor);
	/// @brief 確認通道在本次飛行可用、時間非遞減且值的類型相符，否則拋出例外。
	void validate_publish(Core::DebugTelemetryChannelId id,
	                      Core::DebugSimulationTime time,
	                      const Core::DebugTelemetryValue& value) const;
	/// @brief 套用並移除截至指定取樣時間的所有待處理更新。
	void apply_updates_through(Core::DebugSimulationTime sample_time);
	/// @brief 依固定頻率將樣本序號換算為奈秒，超出範圍時拋出例外。
	static Core::DebugSimulationTime sample_time(std::uint64_t sequence);

	mutable std::mutex mutex_;
	std::vector<Core::DebugTelemetryChannelDescriptor> channels_;
	std::vector<bool> declared_this_flight_;
	std::vector<std::optional<Core::DebugTelemetryValue>> latest_values_;
	std::vector<std::optional<Core::DebugTelemetryValue>> sampled_values_;
	std::deque<TimedUpdate> updates_;
	std::optional<Core::DebugSimulationTime> last_publish_time_;
	std::optional<Core::DebugSimulationTime> last_sample_request_;
	std::uint64_t next_sample_sequence_ = 0;
	std::uint64_t failure_sequence_ = 0;
	std::uint64_t flight_failure_count_ = 0;
	Core::DebugTelemetryChannelId failure_channel_id_ = 0;
	Core::DebugSimulationTime failure_time_ = {};
	bool publication_failed_ = false;
	char failure_message_[kDebugTelemetryFailureMessageCapacity] = {};
	bool schema_locked_ = false;
	bool flight_active_ = false;
	bool schema_sealed_ = false;
};
}
}
