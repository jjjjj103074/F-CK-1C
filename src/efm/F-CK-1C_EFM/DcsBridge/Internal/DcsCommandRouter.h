#pragma once

#include "../../Core/Contracts/Commands.h"

#include <cstddef>

namespace DcsBridge
{
enum class DcsCommandMappingStatus
{
	Mapped,
	IgnoredRelease,
	IgnoredCommand,
	UnknownCommand,
	InvalidValue,
	InvalidBindingTable
};

enum class CommandBindingError
{
	None,
	DuplicateId,
	InvalidRule
};

struct CommandTableValidation
{
	CommandBindingError error = CommandBindingError::None;
	int command_id = 0;
	std::size_t binding_count = 0;
};

struct DcsCommandMapping
{
	DcsCommandMappingStatus status = DcsCommandMappingStatus::UnknownCommand;
	Core::Command command;
	CommandTableValidation table_validation;

	/// @brief 判斷映射結果是否含可派送的核心命令。
	bool should_dispatch() const
	{
		return status == DcsCommandMappingStatus::Mapped;
	}
};

/// @brief 回傳繫結表的驗證結果與項目數，繫結規則錯誤優先於重複識別碼。
CommandTableValidation validate_command_bindings();
/// @brief 依 DCS 命令與數值查詢核心繫結，回傳映射結果及失敗原因。
DcsCommandMapping inspect_command_binding(int command, float value);
/// @brief 略過座艙路由與刻意忽略的命令，將其餘 DCS 命令映射為核心操作。
DcsCommandMapping map_command(int command, float value);
}
