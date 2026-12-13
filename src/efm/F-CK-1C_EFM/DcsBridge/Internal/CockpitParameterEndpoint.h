#pragma once

#include "CockpitParameterEvents.h"
#include "../../include/Cockpit/ccParametersAPI.h"

#include <cmath>
#include <cstring>
#include <optional>
#include <string>

namespace DcsBridge
{
namespace Internal
{
enum class CockpitParameterAccess
{
	Read,
	Write
};

struct CockpitParameterReadResult
{
	bool success = false;
	double value = 0.0;
	std::optional<CockpitParameterEvent> event;
	bool invalid_numeric = false;
};

struct CockpitParameterWriteResult
{
	bool success = false;
	std::optional<CockpitParameterEvent> event;
};

/// @brief 管理單個 DCS 座艙參數的控制代碼、讀寫方向與可用性事件。
class CockpitParameterEndpoint final
{
public:
	/// @brief 設定參數名稱及允許的讀寫方向。
	CockpitParameterEndpoint(const char* name = nullptr, CockpitParameterAccess access = CockpitParameterAccess::Read)
	    : name_(name),
	      access_(access)
	{
	}

	/// @brief 清除錯誤原因及可用狀態，保留已取得的參數控制代碼。
	void reset()
	{
		availability_ = Availability::Unknown;
		failure_reason_ = nullptr;
	}

	/// @brief 透過座艙接口讀取有限數值，並回傳錯誤或恢復事件。
	CockpitParameterReadResult read_number(const cockpit_param_api& api)
	{
		if (access_ != CockpitParameterAccess::Read)
		{
			return { false, 0.0, record_failure({ "wrong_access" }) };
		}
		if (!ensure_handle(api))
		{
			return { false, 0.0, record_failure({ "missing_handle" }) };
		}
		if (api.pfn_ed_cockpit_parameter_value_to_number == nullptr)
		{
			return { false, 0.0, record_failure({ "api_unavailable" }) };
		}
		double value = 0.0;
		// 取得數值並驗證有限性
		if (!api.pfn_ed_cockpit_parameter_value_to_number(handle_, value, false))
		{
			return { false, 0.0, record_failure({ "unreadable_value" }) };
		}
		if (!std::isfinite(value))
		{
			return { false, 0.0, record_failure({ "invalid_numeric", value, true }), true };
		}
		return { true, value, record_available() };
	}

	/// @brief 檢查數值及寫入接口，回傳寫入結果與可選事件。
	CockpitParameterWriteResult write_number(const cockpit_param_api& api, double value)
	{
		if (access_ != CockpitParameterAccess::Write)
		{
			return { false, record_failure({ "wrong_access" }) };
		}
		if (!std::isfinite(value))
		{
			return { false, record_failure({ "invalid_numeric", value, true }) };
		}
		if (!ensure_handle(api))
		{
			return { false, record_failure({ "missing_handle" }) };
		}
		if (api.pfn_ed_cockpit_update_parameter_with_number == nullptr)
		{
			return { false, record_failure({ "api_unavailable" }) };
		}

		// 寫入數值並記錄可用性變化
		api.pfn_ed_cockpit_update_parameter_with_number(handle_, value);
		return { true, record_available() };
	}

	/// @brief 透過座艙接口寫入字串，回傳寫入結果與可選事件。
	CockpitParameterWriteResult write_string(const cockpit_param_api& api, const std::string& value)
	{
		if (access_ != CockpitParameterAccess::Write)
		{
			return { false, record_failure({ "wrong_access" }) };
		}
		if (!ensure_handle(api))
		{
			return { false, record_failure({ "missing_handle" }) };
		}
		if (api.pfn_ed_cockpit_update_parameter_with_string == nullptr)
		{
			return { false, record_failure({ "api_unavailable" }) };
		}

		// 寫入字串並記錄可用性變化
		api.pfn_ed_cockpit_update_parameter_with_string(handle_, value.c_str());
		return { true, record_available() };
	}

private:
	struct Failure
	{
		const char* reason = nullptr;
		double value = 0.0;
		bool has_value = false;
	};

	enum class Availability
	{
		Unknown,
		Available,
		Unavailable
	};

	/// @brief 使用已保存的控制代碼或依名稱查詢；取得時回傳 true。
	bool ensure_handle(const cockpit_param_api& api)
	{
		if (handle_ != nullptr)
		{
			return true;
		}
		if (api.pfn_ed_cockpit_get_parameter_handle == nullptr)
		{
			return false;
		}
		handle_ = api.pfn_ed_cockpit_get_parameter_handle(name_);
		return handle_ != nullptr;
	}

	/// @brief 保存不可用狀態，僅在首次遇到原因或原因變動時回傳錯誤事件。
	std::optional<CockpitParameterEvent> record_failure(Failure failure)
	{
		const bool repeated = availability_ == Availability::Unavailable && failure_reason_ != nullptr &&
		                      std::strcmp(failure_reason_, failure.reason) == 0;
		availability_ = Availability::Unavailable;
		failure_reason_ = failure.reason;
		if (repeated)
		{
			return std::nullopt;
		}
		return CockpitParameterEvent{ CockpitParameterEventType::Error,
			                          name_,
			                          failure.reason,
			                          failure.value,
			                          failure.has_value };
	}

	/// @brief 標記端點可用，只在從不可用狀態恢復時回傳事件。
	std::optional<CockpitParameterEvent> record_available()
	{
		const bool recovered = availability_ == Availability::Unavailable;
		availability_ = Availability::Available;
		failure_reason_ = nullptr;
		if (!recovered)
		{
			return std::nullopt;
		}
		return CockpitParameterEvent{ CockpitParameterEventType::Recovery, name_ };
	}

	const char* name_ = nullptr;
	void* handle_ = nullptr;
	CockpitParameterAccess access_ = CockpitParameterAccess::Read;
	Availability availability_ = Availability::Unknown;
	const char* failure_reason_ = nullptr;
};

/// @brief 以參數名稱建立可讀取的座艙端點。
inline CockpitParameterEndpoint cockpit_parameter_reader(const char* name)
{
	return { name, CockpitParameterAccess::Read };
}

/// @brief 以參數名稱建立可寫入的座艙端點。
inline CockpitParameterEndpoint cockpit_parameter_writer(const char* name)
{
	return { name, CockpitParameterAccess::Write };
}
}
}
