#pragma once

#include "../../Core/Contracts/Events.h"

namespace DcsBridge
{
struct DcsDamageMapping
{
	bool mapped = false;
	Core::DamageEvent event;
};

/// @brief 以 DCS 元件索引查找核心損傷區域與區段，完整度沿用輸入值。未繫結的元件回傳未映射。
DcsDamageMapping map_damage(int element, double integrity);
}
