#pragma once

#include "BridgeContext.h"

#include <exception>

namespace DcsBridge
{
namespace Internal
{
/// @brief 保存程序共用橋接環境及建立環境管理器時的例外。
class ProcessBridgeContext final
{
public:
	/// @brief 以座艙介面供應器、核心工廠與模組位址建立環境管理器，保留建立時的例外。
	ProcessBridgeContext(CockpitApiProvider cockpit_api_provider,
	                     CoreFactory core_factory,
	                     const void* module_address) noexcept;

	ProcessBridgeContext(const ProcessBridgeContext&) = delete;
	ProcessBridgeContext& operator=(const ProcessBridgeContext&) = delete;

	/// @brief 依初始設定路徑取得共用環境，管理器建立失敗時重新拋出保存的例外。
	BridgeContext& get(const char* initial_config_path);
	/// @brief 回傳已建立環境的事件日誌，環境尚不可用時回傳空指標。
	EventLog* try_event_log() const noexcept;

private:
	// 涵蓋程序生命週期的橋接環境管理器
	// 避開 Windows 載入器鎖下的檔案 I/O 與執行緒等待
	BridgeContextOwner* owner_ = nullptr;
	std::exception_ptr initialization_error_;
};
}
}
