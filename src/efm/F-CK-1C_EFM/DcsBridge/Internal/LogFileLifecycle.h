#pragma once

#include <string>

namespace DcsBridge
{
namespace Internal
{
enum class LogFileOperation
{
	None,
	ResolvePath,
	CreateDirectory,
	RemoveOld,
	RotateActive
};

/// @brief 將日誌準備階段轉成診斷用識別字。
const char* log_file_operation_name(LogFileOperation operation);

struct LogFilePreparation
{
	std::string active_path;
	bool ready = false;
	int error_code = 0;
	LogFileOperation failed_operation = LogFileOperation::None;
};

/// @brief 在模組 log 目錄準備活動日誌路徑並輪替舊檔，回傳路徑與失敗階段。
LogFilePreparation prepare_rotating_log_file(const char* module_root, const char* active_file_name);
}
}
