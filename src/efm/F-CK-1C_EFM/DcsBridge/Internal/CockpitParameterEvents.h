#pragma once

#include <array>
#include <cstddef>
#include <stdexcept>

namespace DcsBridge
{
namespace Internal
{
enum class CockpitParameterEventType
{
	Error,
	Recovery
};

struct CockpitParameterEvent
{
	CockpitParameterEventType type = CockpitParameterEventType::Error;
	const char* parameter_name = nullptr;
	const char* reason = nullptr;
	double value = 0.0;
	bool has_value = false;
};

inline constexpr std::size_t kCockpitParameterEventCapacity = 64;

/// @brief 以固定容量保存座艙參數錯誤與恢復事件。
struct CockpitParameterEvents
{
	std::array<CockpitParameterEvent, kCockpitParameterEventCapacity> items = {};
	std::size_t count = 0;

	/// @brief 回傳附加單筆事件的副本；超過固定容量時拋出例外。
	CockpitParameterEvents with_event(const CockpitParameterEvent& event) const
	{
		if (count >= items.size())
		{
			throw std::overflow_error("Cockpit parameter event capacity exceeded.");
		}
		CockpitParameterEvents result = *this;
		result.items[result.count++] = event;
		return result;
	}

	/// @brief 將另一批事件按順序附加至副本並回傳。
	CockpitParameterEvents merged(const CockpitParameterEvents& other) const
	{
		CockpitParameterEvents result = *this;
		for (std::size_t index = 0; index < other.count; ++index)
		{
			result = result.with_event(other.items[index]);
		}
		return result;
	}
};
}
}
