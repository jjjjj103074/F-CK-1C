#pragma once

#include "../../Core/Contracts/FrameContracts.h"

#include <deque>
#include <mutex>
#include <optional>

namespace DcsBridge
{
namespace Internal
{
/// @brief 保存最近的模擬輸出及尚未領取的質量增減。
class OutputStore final
{
public:
	OutputStore() = default;
	OutputStore(const OutputStore&) = delete;
	OutputStore& operator=(const OutputStore&) = delete;

	/// @brief 發布一份畫面輸出，並排入輸出中的有效質量增減。
	void publish(const Core::FrameOutput& output);
	/// @brief 清除前一航次的待領質量增減，再發布啟動輸出。
	void publish_start(const Core::FrameOutput& output);
	/// @brief 回傳最近的畫面輸出副本；尚未發布或已釋放時回傳空值。
	std::optional<Core::FrameOutput> read() const;
	/// @brief 領取最早排入的質量增減；佇列為空時回傳不可用結果。
	Core::MassDeltaResult take_mass_delta();
	/// @brief 清空輸出及待領的質量增減，並標記已釋放。
	void mark_released();
	/// @brief 回傳目前是否已標記釋放。
	bool is_released() const;

private:
	/// @brief 在持有 mutex_ 時更新快照、排入有效質量增減並解除釋放標記。
	void publish_locked(const Core::FrameOutput& output);

	mutable std::mutex mutex_;
	std::optional<Core::FrameOutput> latest_;
	std::deque<Core::MassDelta> mass_delta_queue_;
	bool released_ = false;
};
}
}
