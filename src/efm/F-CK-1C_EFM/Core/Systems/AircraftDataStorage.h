#pragma once

#include "../Contracts/AircraftData.h"

#include <array>
#include <optional>
#include <tuple>
#include <type_traits>

namespace Core
{
namespace Systems
{
namespace Detail
{
template <typename Variant> class AircraftDataStorageFor;

// 各固定資料識別碼的槽位按 AircraftDataValue 排列並直接儲存對應型別
template <typename... Types> class AircraftDataStorageFor<std::variant<Types...>> final
{
public:
	/// @brief 取得指定型別的可修改槽位。
	template <typename T> std::optional<T>& get()
	{
		return std::get<std::optional<T>>(values_);
	}

	/// @brief 取得指定型別的唯讀槽位。
	template <typename T> const std::optional<T>& get() const
	{
		return std::get<std::optional<T>>(values_);
	}

	/// @brief 依識別碼對應的索引檢查槽位是否已有值。
	bool has(std::size_t index) const
	{
		static constexpr std::array<bool (*)(const AircraftDataStorageFor&), sizeof...(Types)> readers = {
			+[](const AircraftDataStorageFor& storage)
			{
			    return storage.template get<Types>().has_value();
			}...
		};
		return readers.at(index)(*this);
	}

	/// @brief 有初值時依型別寫入，否則清除索引對應的槽位。
	void initialize(std::size_t index, const std::optional<std::variant<Types...>>& value)
	{
		// 依初值型別寫入對應槽位
		if (value)
		{
			assign(*value);
			return;
		}

		// 依索引重設未提供初值的槽位
		static constexpr std::array<void (*)(AircraftDataStorageFor&), sizeof...(Types)> resetters = {
			+[](AircraftDataStorageFor& storage)
			{
			    storage.template get<Types>().reset();
			}...
		};
		resetters.at(index)(*this);
	}

	/// @brief 依變體內的實際型別將資料寫入槽位。
	void assign(const std::variant<Types...>& value)
	{
		std::visit(
		    [this](const auto& typed)
		    {
			    this->template get<std::decay_t<decltype(typed)>>() = typed;
		    },
		    value);
	}

	/// @brief 清空所有槽位的目前值。
	void clear()
	{
		std::apply(
		    [](auto&... values)
		    {
			    (values.reset(), ...);
		    },
		    values_);
	}

	/// @brief 將目前有值的槽位覆寫至目標，保留對方其餘欄位。
	void commit_to(AircraftDataStorageFor& target) const
	{
		(copy_if_present(target, get<Types>()), ...);
	}

private:
	/// @brief 在型別對應的來源欄位有值時，更新目標槽位。
	template <typename T> static void copy_if_present(AircraftDataStorageFor& target, const std::optional<T>& value)
	{
		if (value)
		{
			target.template get<T>() = value;
		}
	}

	std::tuple<std::optional<Types>...> values_;
};

using AircraftDataStorage = AircraftDataStorageFor<AircraftDataValue>;
}
}
}
