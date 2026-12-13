#pragma once

#include "DcsIds/CockpitParams.g.h"
#include "include/Cockpit/ccParametersAPI.h"

#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace Tests
{
/// @brief 測試座艙參數的值、可用狀態與字串寫入次數
struct FakeCockpitParameter
{
	const char* name = nullptr;
	double value = 0.0;
	std::string text;
	std::size_t string_write_count = 0;
	bool available = true;
};

/// @brief 為 DCS 座艙參數回呼提供執行緒專屬的測試資料
class FakeCockpitParameters final
{
public:
	/// @brief 登錄兩種座艙參數目錄，同一執行緒只能啟用一個測試物件。
	FakeCockpitParameters()
	{
		// 確認執行緒未綁定其他座艙測試物件
		if (active_fixture() != nullptr)
		{
			throw std::logic_error("Only one fake cockpit parameter fixture may be active.");
		}

		// 登錄橋接層使用的座艙參數
		for (const DcsIds::CockpitParams::Entry& entry : DcsIds::CockpitParams::Catalog)
		{
			parameters_.push_back({ entry.name });
		}

		// 綁定回呼查詢來源並登錄原始座艙參數
		active_fixture() = this;
		for (const DcsIds::RawCockpitParams::Entry& entry : DcsIds::RawCockpitParams::Catalog)
		{
			parameters_.push_back({ entry.name });
		}
	}

	/// @brief 解除執行緒的座艙測試物件綁定。
	~FakeCockpitParameters()
	{
		active_fixture() = nullptr;
	}

	FakeCockpitParameters(const FakeCockpitParameters&) = delete;
	FakeCockpitParameters& operator=(const FakeCockpitParameters&) = delete;

	/// @brief 設定指定座艙參數的數值
	void set(const char* name, double value)
	{
		find(name)->value = value;
	}

	/// @brief 控制指定座艙參數能否取得控制代碼
	void set_available(const char* name, bool available)
	{
		find(name)->available = available;
	}

	/// @brief 取得指定座艙參數的數值
	double value(const char* name)
	{
		return find(name)->value;
	}

	/// @brief 取得指定座艙參數的字串
	const std::string& text(const char* name)
	{
		return find(name)->text;
	}

	/// @brief 取得指定座艙參數的字串寫入次數
	std::size_t string_write_count(const char* name)
	{
		return find(name)->string_write_count;
	}

	/// @brief 取得可用參數的控制代碼，未登錄或無法使用時回傳空指標
	void* handle(const char* name)
	{
		FakeCockpitParameter* parameter = find(name);
		return parameter != nullptr && parameter->available ? parameter : nullptr;
	}

	/// @brief 建立使用測試資料的 DCS 座艙參數回呼表
	cockpit_param_api api()
	{
		cockpit_param_api result = {};
		result.pfn_ed_cockpit_get_parameter_handle = get_parameter_handle;
		result.pfn_ed_cockpit_update_parameter_with_string = update_string;
		result.pfn_ed_cockpit_update_parameter_with_number = update_number;
		result.pfn_ed_cockpit_parameter_value_to_number = read_number;
		return result;
	}

private:
	/// @brief 取得目前執行緒綁定的座艙參數測試物件
	static FakeCockpitParameters*& active_fixture()
	{
		static thread_local FakeCockpitParameters* fixture = nullptr;
		return fixture;
	}

	/// @brief 透過目前執行緒的測試物件查詢參數控制代碼
	static void* get_parameter_handle(const char* name)
	{
		return active_fixture()->handle(name);
	}

	/// @brief 透過控制代碼更新座艙參數數值
	static void update_number(void* handle, double value)
	{
		static_cast<FakeCockpitParameter*>(handle)->value = value;
	}

	/// @brief 透過控制代碼更新座艙參數字串並累計寫入次數
	static void update_string(void* handle, const char* value)
	{
		FakeCockpitParameter* parameter = static_cast<FakeCockpitParameter*>(handle);
		parameter->text = value;
		++parameter->string_write_count;
	}

	/// @brief 透過控制代碼讀取原始數值，固定回報讀取成功
	static bool read_number(const void* handle, double& result, bool interpolated)
	{
		(void)interpolated;
		result = static_cast<const FakeCockpitParameter*>(handle)->value;
		return true;
	}

	/// @brief 依名稱尋找已登錄的參數，名稱不存在時回傳空指標
	FakeCockpitParameter* find(const char* name)
	{
		for (FakeCockpitParameter& parameter : parameters_)
		{
			if (std::strcmp(parameter.name, name) == 0)
			{
				return &parameter;
			}
		}
		return nullptr;
	}

	std::vector<FakeCockpitParameter> parameters_;
};
}
