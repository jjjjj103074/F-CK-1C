#pragma once

namespace Core::Systems::Dflcc
{
class Executive;

/// @brief 啟用 DFLCC 的週期排程。
class StartupAndRestart final
{
public:
	/// @brief 綁定 DFLCC 的排程器，其生命週期須涵蓋啟動元件。
	explicit StartupAndRestart(Executive& executive);

	/// @brief 啟用 Executive，讓外層模擬時間開始推進週期排程。
	/// @throws std::logic_error Executive 已啟動。
	void start();

private:
	Executive& executive_;
};
}
