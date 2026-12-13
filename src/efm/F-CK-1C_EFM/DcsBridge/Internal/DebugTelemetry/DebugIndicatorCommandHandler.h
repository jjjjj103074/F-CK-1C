#pragma once

namespace DcsBridge
{
namespace Internal
{
class BridgeContext;

/// @brief 處理除錯顯示切換命令；回傳此命令識別碼是否由本介面處理。
bool handle_debug_indicator_command(BridgeContext& context, int command, float value);
}
}
