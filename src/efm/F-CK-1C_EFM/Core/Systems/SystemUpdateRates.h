#pragma once

#include <cstdint>

namespace Core
{
namespace Systems
{
// NASA F-16XL DFLCS 的參考頻率
inline constexpr std::uint32_t kF16XlDflcsReferenceUpdateRateHz = 64;

// 個別設備頻率未經確認時採用的專案模型更新率
inline constexpr std::uint32_t kProjectDefinedFallbackUpdateRateHz = 64;

// 飛控致動器模型的專案數值積分頻率
inline constexpr std::uint32_t kFlightControlActuationProjectUpdateRateHz = 256;
}
}
