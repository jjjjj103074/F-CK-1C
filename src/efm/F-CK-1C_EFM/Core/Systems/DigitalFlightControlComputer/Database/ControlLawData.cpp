#include "ControlLawData.h"

#include "Common/Configuration/Configuration.h"

#include <stdexcept>
#include <utility>

namespace
{
/// @brief 回傳由 FM/DFLCC/ControlLaws.jsonc 載入並驗證的控制律設定。
/// @throws std::runtime_error 設定載入失敗。
Core::Systems::Dflcc::ControlLawConfiguration load_control_law_configuration()
{
	// 載入控制律設定
	auto result = ::Configuration::load<Core::Systems::Dflcc::ControlLawConfiguration>("DFLCC/ControlLaws.jsonc");

	// 載入失敗時中止初始化
	if (!result.succeeded())
		throw std::runtime_error("ControlLawData 初始化失敗：控制律設定載入失敗");
	return std::move(result.value());
}
}

namespace Core::Systems::Dflcc
{
ControlLawData::ControlLawData()
    : configuration(load_control_law_configuration())
{
}
}
