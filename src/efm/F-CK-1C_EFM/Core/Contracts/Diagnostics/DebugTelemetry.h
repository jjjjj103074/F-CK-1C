#pragma once

#include "DebugTelemetryTypes.h"

#include <exception>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace Core
{
class DebugTelemetrySink;

enum class DebugTelemetryPublishErrorPolicy
{
	IsolateAndReport,
	ReportAndRethrow
};

struct DebugTelemetryPublishFailure
{
	DebugTelemetryChannelId channel_id = 0;
	DebugSimulationTime simulation_time = {};
	const char* message = nullptr;
};

template <typename T> class DebugTelemetryChannel final
{
public:
	/// @brief 建立尚未登記的遙測通道參考。
	DebugTelemetryChannel() = default;

	/// @brief 將指定模擬時間的型別化數值發布至通道。未登記的通道會拒絕發布。
	void publish(DebugSimulationTime time, const T& value) const;
	/// @brief 通道已綁定遙測接收器時回傳 true。
	bool valid() const noexcept
	{
		return sink_ != nullptr;
	}

private:
	/// @brief 從遙測接收器與通道識別碼建立通道參考。
	DebugTelemetryChannel(DebugTelemetrySink& sink, DebugTelemetryChannelId id)
	    : sink_(&sink),
	      id_(id)
	{
	}

	DebugTelemetrySink* sink_ = nullptr;
	DebugTelemetryChannelId id_ = 0;

	friend class DebugTelemetrySink;
};

template <typename T> struct DebugTelemetryType;

template <> struct DebugTelemetryType<double>
{
	static constexpr DebugTelemetryValueType value = DebugTelemetryValueType::Double;
};

template <> struct DebugTelemetryType<std::int64_t>
{
	static constexpr DebugTelemetryValueType value = DebugTelemetryValueType::SignedInteger;
};

template <> struct DebugTelemetryType<bool>
{
	static constexpr DebugTelemetryValueType value = DebugTelemetryValueType::Boolean;
};

template <> struct DebugTelemetryType<std::string>
{
	static constexpr DebugTelemetryValueType value = DebugTelemetryValueType::Text;
};

class DebugTelemetrySink
{
public:
	/// @brief 以指定的發布錯誤處理策略建立遙測接收器。
	explicit DebugTelemetrySink(DebugTelemetryPublishErrorPolicy error_policy)
	    : error_policy_(error_policy)
	{
	}

	/// @brief 銷毀遙測接收器。
	virtual ~DebugTelemetrySink() = default;

	/// @brief 以描述資料及數值型別登記通道，回傳可發布的通道參考。
	template <typename T> DebugTelemetryChannel<T> declare_channel(DebugTelemetryChannelDescriptor descriptor)
	{
		descriptor.value_type = DebugTelemetryType<T>::value;
		return DebugTelemetryChannel<T>(*this, declare_channel_impl(std::move(descriptor)));
	}

protected:
	/// @brief 登記通道描述並回傳通道識別碼。
	virtual DebugTelemetryChannelId declare_channel_impl(DebugTelemetryChannelDescriptor descriptor) = 0;
	/// @brief 保存指定通道、時間及數值的遙測樣本。
	virtual void publish_impl(DebugTelemetryChannelId id, DebugSimulationTime time, DebugTelemetryValue value) = 0;
	/// @brief 回報指定的遙測發布失敗。
	virtual void report_publish_failure_impl(const DebugTelemetryPublishFailure& failure) noexcept = 0;

private:
	/// @brief 發布型別化數值，失敗時回報後按接收器策略處理例外。
	template <typename T> void publish_value(DebugTelemetryChannelId id, DebugSimulationTime time, const T& value)
	{
		// 發布遙測數值
		try
		{
			publish_impl(id, time, DebugTelemetryValue(value));
		}
		// 回報失敗並按策略決定是否重新擲出例外
		catch (const std::exception& error)
		{
			report_publish_failure_impl({ id, time, error.what() });
			if (error_policy_ == DebugTelemetryPublishErrorPolicy::ReportAndRethrow)
			{
				throw;
			}
		}
		catch (...)
		{
			report_publish_failure_impl({ id, time, "Unknown debug telemetry publication failure." });
			if (error_policy_ == DebugTelemetryPublishErrorPolicy::ReportAndRethrow)
			{
				throw;
			}
		}
	}

	const DebugTelemetryPublishErrorPolicy error_policy_;

	template <typename T> friend class DebugTelemetryChannel;
};

template <typename T> void DebugTelemetryChannel<T>::publish(DebugSimulationTime time, const T& value) const
{
	if (sink_ == nullptr)
	{
		throw std::logic_error("Debug telemetry channel was not declared.");
	}
	sink_->publish_value(id_, time, value);
}
}
