#pragma once

#include <chrono>

namespace Core::Systems::Dflcc
{
struct SystemStatusTables;

/// @brief 故障管理的排程元件，目前只綁定資料分區。
class FailureManager final
{
public:
	/// @brief 綁定資料分區參照，分區的生命週期須涵蓋元件。
	/// @param system_status 系統狀態分區。
	explicit FailureManager(SystemStatusTables& system_status);

	/// @brief 接收 Executive 的週期呼叫後直接返回。
	/// @param scheduled_time 預定執行的絕對模擬時間，目前未使用。
	/// @param dt_s 任務週期（秒），目前未使用。
	void step(std::chrono::nanoseconds scheduled_time, double dt_s);

private:
	SystemStatusTables& system_status_;
};
}
