#pragma once

#include <stdexcept>
#include <string>
#include <utility>

namespace Core
{
enum class ExecutionOwnerType
{
	System,
	SimulationModel
};

struct ExecutionErrorDetails
{
	ExecutionOwnerType owner_type;
	std::string owner;
	std::string operation;
	std::string reason;
};

class ExecutionError final : public std::runtime_error
{
public:
	/// @brief 保存執行者、操作及失敗原因，例外訊息取自原因。
	explicit ExecutionError(ExecutionErrorDetails details)
	    : std::runtime_error(details.reason),
	      details_(std::move(details))
	{
	}

	/// @brief 回傳此例外的執行診斷參考。
	const ExecutionErrorDetails& details() const noexcept
	{
		return details_;
	}

private:
	const ExecutionErrorDetails details_;
};
}
