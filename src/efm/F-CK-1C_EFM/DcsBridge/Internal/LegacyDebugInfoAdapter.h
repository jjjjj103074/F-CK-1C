#pragma once

#include <cstddef>

namespace DcsBridge
{
namespace Internal
{
/// @brief 回傳舊式除錯資訊接口是否啟用；此模組固定回傳 false。
inline bool legacy_debug_info_enabled() noexcept
{
	return false;
}

/// @brief 若緩衝區可寫入則輸出空字串，回傳內容長度零。
inline std::size_t clear_legacy_debug_watch_buffer(char* buffer, std::size_t max_length) noexcept
{
	if (buffer != nullptr && max_length > 0)
	{
		buffer[0] = '\0';
	}
	return 0;
}
}
}
