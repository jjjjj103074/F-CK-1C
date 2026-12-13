#include "SystemPipelineDataAccess.h"

#include <stdexcept>
#include <string>
#include <typeindex>
#include <utility>

namespace Core
{
namespace Systems
{
namespace
{
/// @brief 按飛機資料變體的順序建立槽位型別表。
template <std::size_t... Indices>
std::array<std::type_index, sizeof...(Indices)> make_aircraft_data_types(std::index_sequence<Indices...>)
{
	return { std::type_index(typeid(std::variant_alternative_t<Indices, AircraftDataValue>))... };
}

static_assert(std::variant_size<AircraftDataValue>::value == kAircraftDataSlotCount,
              "AircraftData IDs and value types must have the same size.");

const auto kAircraftDataTypes = make_aircraft_data_types(std::make_index_sequence<kAircraftDataSlotCount>{});

/// @brief 回傳資料識別碼所對應的契約型別。
std::type_index expected_type(AircraftDataId id)
{
	return kAircraftDataTypes[Detail::slot(id)];
}
}

namespace Detail
{
std::size_t slot(AircraftDataId id)
{
	const std::size_t value = static_cast<std::size_t>(id);
	if (value >= kAircraftDataSlotCount)
	{
		throw std::logic_error("AircraftData key has an invalid ID.");
	}
	return value;
}

void validate_key(const AircraftDataDescriptor& descriptor)
{
	// 驗證識別碼及名稱
	(void)slot(descriptor.id);
	if (descriptor.name == nullptr || descriptor.name[0] == '\0')
	{
		throw std::logic_error("AircraftData key requires a name.");
	}

	// 比對槽位契約的型別
	if (expected_type(descriptor.id) != descriptor.type)
	{
		throw std::logic_error(std::string("AircraftData key type mismatch: ") + descriptor.name);
	}
}
}

AircraftDataSnapshot::AircraftDataSnapshot(const Storage& storage)
    : storage_(storage)
{
}

void AircraftDataSnapshot::validate_read_key(const AircraftDataDescriptor& descriptor)
{
	Detail::validate_key(descriptor);
}

bool AircraftDataSnapshot::has_value(const AircraftDataDescriptor& descriptor) const
{
	Detail::validate_key(descriptor);
	return storage_.has(Detail::slot(descriptor.id));
}

void AircraftDataSnapshot::throw_uninitialized(const char* name)
{
	throw std::logic_error(std::string("AircraftData value is not initialized: ") + name);
}

AircraftDataView::AircraftDataView(const AircraftDataSnapshot& snapshot, const ReadableMask& readable)
    : snapshot_(&snapshot),
      readable_(&readable)
{
}

void AircraftDataView::require_declared(const AircraftDataDescriptor& descriptor) const
{
	Detail::validate_key(descriptor);
	if (!(*readable_)[Detail::slot(descriptor.id)])
	{
		throw std::logic_error(std::string("System read undeclared AircraftData: ") + descriptor.name);
	}
}

void SystemResult::activate_publications(const std::array<bool, kAircraftDataSlotCount>& writable)
{
	writable_ = writable;
}

void SystemResult::clear()
{
	writable_.fill(false);
	pending_.clear();
}

void SystemResult::publish_value(const AircraftDataDescriptor& descriptor, const AircraftDataValue& value)
{
	// 驗證資料鍵與發布權限
	Detail::validate_key(descriptor);
	const std::size_t index = Detail::slot(descriptor.id);
	if (!writable_[index])
	{
		throw std::logic_error(std::string("System published undeclared AircraftData: ") + descriptor.name);
	}

	// 拒絕同一批次對相同欄位的重複寫入
	if (pending_.has(index))
	{
		throw std::logic_error(std::string("System published AircraftData twice in one step: ") + descriptor.name);
	}

	// 將值寫入批次暫存結果
	pending_.assign(value);
}
}
}
