#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace Core
{
using DebugSimulationTime = std::chrono::nanoseconds;
using DebugTelemetryChannelId = std::uint32_t;

enum class DebugTelemetryValueType
{
	Double,
	SignedInteger,
	Boolean,
	Text
};

/// @brief 遙測通道的名稱、型別、單位及顯示文字。
struct DebugTelemetryChannelDescriptor
{
	std::string name;
	std::string label;
	DebugTelemetryValueType value_type = DebugTelemetryValueType::Double;
	std::string unit;
	std::string description;
};

using DebugTelemetryValue = std::variant<double, std::int64_t, bool, std::string>;

/// @brief 遙測通道描述及各通道的最近數值。
struct DebugTelemetrySnapshot
{
	std::vector<DebugTelemetryChannelDescriptor> channels;
	std::vector<std::optional<DebugTelemetryValue>> values;
};

/// @brief 同一模擬時間的遙測樣本序號與各通道數值。
struct DebugTelemetrySample
{
	std::uint64_t sequence = 0;
	DebugSimulationTime simulation_time = {};
	std::vector<std::optional<DebugTelemetryValue>> values;
};
}
