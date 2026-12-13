#pragma once

#include "ConfigurationTools.h"

#include <utility>
#include <variant>

namespace Configuration
{
/// @brief 一次載入的結果，僅保存完整設定或失敗診斷其中之一。
template <typename T> class [[nodiscard]] LoadResult final
{
public:
	/// @brief 以完整設定值建立並回傳成功結果。
	static LoadResult success(T value)
	{
		return LoadResult(Storage(std::in_place_index<0>, std::move(value)));
	}

	/// @brief 以失敗診斷建立並回傳錯誤結果。
	static LoadResult failure(Diagnostic error)
	{
		return LoadResult(Storage(std::in_place_index<1>, std::move(error)));
	}

	/// @brief 表示是否已取得完整且通過驗證的設定。
	bool succeeded() const noexcept
	{
		return result_.index() == 0;
	}

	/// @brief 取得成功設定；失敗結果呼叫此方法會拋出 std::bad_variant_access。
	T& value()
	{
		return std::get<0>(result_);
	}
	/// @brief 回傳成功設定的唯讀參考。失敗結果會拋出 std::bad_variant_access。
	const T& value() const
	{
		return std::get<0>(result_);
	}

	/// @brief 取得失敗診斷；成功結果呼叫此方法會拋出 std::bad_variant_access。
	const Diagnostic& error() const
	{
		return std::get<1>(result_);
	}

private:
	using Storage = std::variant<T, Diagnostic>;

	/// @brief 接管保存設定或失敗診斷的內部結果。
	explicit LoadResult(Storage result)
	    : result_(std::move(result))
	{
	}

	Storage result_;
};
}
