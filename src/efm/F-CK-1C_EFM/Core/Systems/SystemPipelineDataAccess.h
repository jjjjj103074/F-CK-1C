#pragma once

#include "SystemPipeline.h"

namespace Core
{
namespace Systems
{
namespace Detail
{
/// @brief 驗證資料識別碼並換算成固定槽位索引。
std::size_t slot(AircraftDataId id);
/// @brief 檢查描述鍵的識別碼、名稱及契約型別。
void validate_key(const AircraftDataDescriptor& descriptor);
}
}
}
