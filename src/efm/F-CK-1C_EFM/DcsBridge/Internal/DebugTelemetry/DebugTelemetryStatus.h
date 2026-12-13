#pragma once

#include "../../../Core/Contracts/Diagnostics/DebugTelemetryTypes.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace DcsBridge
{
namespace Internal
{
inline constexpr std::size_t kDebugTelemetryFailureMessageCapacity = 256;

/// @brief 目前飛行的發佈失敗摘要，序號用於識別跨飛行的新錯誤。
struct DebugTelemetryHubStatus
{
	std::uint64_t failure_sequence = 0;
	std::uint64_t flight_failure_count = 0;
	Core::DebugTelemetryChannelId channel_id = 0;
	std::int64_t simulation_time_ns = 0;
	bool publication_failed = false;
	std::array<char, kDebugTelemetryFailureMessageCapacity> message = {};
};

/// @brief 除錯 CSV 可寫入狀態、系統錯誤碼與失敗操作名稱。
struct DebugCsvStatus
{
	bool ready = false;
	int error_code = 0;
	const char* failed_operation = nullptr;
};
}
}
