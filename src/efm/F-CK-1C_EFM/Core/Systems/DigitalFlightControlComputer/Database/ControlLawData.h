#pragma once

#include "ControlLawData/Configuration.h"
#include "ControlLawData/State.h"

namespace Core::Systems::Dflcc
{
/// @brief 保存唯讀設定及由 ControlLaws 更新的映射狀態。
struct ControlLawData
{
	/// @brief 從 FM/DFLCC/ControlLaws.jsonc 載入設定，建立初始映射狀態。
	/// @throws std::runtime_error 控制律設定載入失敗。
	ControlLawData();

	const ControlLawConfiguration configuration;
	ControlLawState state;
};
}
