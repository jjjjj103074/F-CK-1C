#pragma once

#include "System.h"
#include "../Contracts/AircraftData.h"
#include "AircraftDataStorage.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <typeindex>
#include <utility>
#include <vector>

namespace Core
{
namespace Systems
{
enum class InitialValueRequirement
{
	Required,
	Optional
};

enum class DispatchResult
{
	Handled,
	Unhandled
};

using CommandHandler = std::function<void(const SystemActionContext&, const Command&)>;
using DamageHandler = std::function<void(const SystemActionContext&, const DamageEvent&)>;
using RepairHandler = std::function<void(const SystemActionContext&, const RepairEvent&)>;

/// @brief 燃油擁有者提供的讀取、修正油量與幀開始處理。
struct FuelManagementHandlers
{
	std::function<FlightFuelState()> read;
	std::function<FuelData()> current_data;
	std::function<void(double)> set_internal;
	std::function<void(const ExternalFuelInput&)> set_external;
	std::function<void(bool)> begin_frame;
};

/// @brief 管線更新使用的幀輸入、飛行觀測及目標模擬時間。
struct SystemFrameInput
{
	const FrameInput& frame;
	const AircraftObservation& observation;
	SystemScheduledTime target_time;
};

struct RuntimeSystem;

struct AircraftDataDescriptor
{
	AircraftDataId id;
	std::type_index type;
	const char* name;
};

/// @brief 某個已完成批次的飛機資料副本。
class AircraftDataSnapshot final
{
public:
	/// @brief 讀取指定型別資料。資料鍵無效或槽位未初始化時擲出例外。
	template <typename T> const T& read(const AircraftDataKey<T>& key) const
	{
		// 驗證識別碼及資料型別
		validate_read_key({ key.id, typeid(T), key.name });

		// 讀取已初始化的槽位
		const std::optional<T>& value = storage_.get<T>();
		if (!value)
		{
			throw_uninitialized(key.name);
		}
		return *value;
	}

	/// @brief 檢查指定資料鍵是否已有初值。
	template <typename T> bool has(const AircraftDataKey<T>& key) const
	{
		return has_value({ key.id, typeid(T), key.name });
	}

private:
	using Storage = Detail::AircraftDataStorage;

	/// @brief 由指定資料儲存建立可獨立讀取的快照。
	explicit AircraftDataSnapshot(const Storage& storage);

	/// @brief 驗證快照讀取的識別碼、名稱與型別。
	static void validate_read_key(const AircraftDataDescriptor& descriptor);
	/// @brief 檢查已驗證的描述鍵是否有初始化值。
	bool has_value(const AircraftDataDescriptor& descriptor) const;
	/// @brief 對無初值的具名資料鍵擲出讀取錯誤。
	[[noreturn]] static void throw_uninitialized(const char* name);

	Storage storage_;

	friend class SystemPipeline;
};

/// @brief 依系統已宣告的讀取遮罩存取共用批次快照。
class AircraftDataView final
{
public:
	/// @brief 從快照讀取系統已宣告且初始化的資料。
	template <typename T> const T& read(const AircraftDataKey<T>& key) const
	{
		require_declared({ key.id, typeid(T), key.name });
		return snapshot_->read(key);
	}

	/// @brief 檢查系統已宣告的資料鍵是否可讀取。
	template <typename T> bool has(const AircraftDataKey<T>& key) const
	{
		require_declared({ key.id, typeid(T), key.name });
		return snapshot_->has(key);
	}

private:
	using ReadableMask = std::array<bool, kAircraftDataSlotCount>;

	/// @brief 以批次快照和允許讀取的欄位建立借用視圖。
	AircraftDataView(const AircraftDataSnapshot& snapshot, const ReadableMask& readable);
	/// @brief 驗證讀取資料鍵及其是否已由系統宣告。
	void require_declared(const AircraftDataDescriptor& descriptor) const;

	const AircraftDataSnapshot* snapshot_;
	const ReadableMask* readable_;

	friend class SystemPipeline;
};

/// @brief 保存單一排程批次尚未提交的系統發布資料。
class SystemResult final
{
public:
	/// @brief 以資料鍵指定的型別寫入本批次暫存結果。
	template <typename T> void publish(const AircraftDataKey<T>& key, const T& value)
	{
		publish_value({ key.id, typeid(T), key.name }, AircraftDataValue(value));
	}

private:
	using PendingStorage = Detail::AircraftDataStorage;

	/// @brief 套用目前系統可發布的欄位遮罩。
	void activate_publications(const std::array<bool, kAircraftDataSlotCount>& writable);
	/// @brief 清除發布權限與前一批次暫存資料。
	void clear();
	/// @brief 驗證具名資料鍵及發布權限，暫存型別相符的值。
	void publish_value(const AircraftDataDescriptor& descriptor, const AircraftDataValue& value);

	std::array<bool, kAircraftDataSlotCount> writable_ = {};
	PendingStorage pending_;

	friend class SystemPipeline;
};

/// @brief 提供各系統在建置期間宣告資料交換及行為的介面。
class SystemSetup final
{
public:
	/// @brief 向此飛行實例的收集端登錄具型別的遙測通道。
	template <typename T> DebugTelemetryChannel<T> declare_debug_channel(DebugTelemetryChannelDescriptor descriptor)
	{
		return debug_telemetry().declare_channel<T>(std::move(descriptor));
	}

	template <typename T>
	/// @brief 登錄資料鍵與啟動時是否須已有初值。
	void read(const AircraftDataKey<T>& key, InitialValueRequirement initial = InitialValueRequirement::Required)
	{
		declare_read({ key.id, typeid(T), key.name }, initial);
	}

	/// @brief 宣告系統發布指定資料鍵，保留未初始化狀態。
	template <typename T> void publish(const AircraftDataKey<T>& key)
	{
		declare_publication({ key.id, typeid(T), key.name }, nullptr);
	}

	/// @brief 宣告指定資料鍵及其型別相符的初值。
	template <typename T> void publish(const AircraftDataKey<T>& key, const T& initial)
	{
		const AircraftDataValue value(initial);
		declare_publication({ key.id, typeid(T), key.name }, &value);
	}

	/// @brief 將識別碼與對應的指令處理器加入系統宣告。
	void register_command_handler(CommandId id, CommandHandler handler);
	/// @brief 將損傷區域與對應的處理器加入系統宣告。
	void register_damage_handler(DamageArea area, DamageHandler handler);
	/// @brief 加入收到修復事件時執行的訂閱處理器。
	void register_repair_handler(RepairHandler handler);
	/// @brief 宣告此系統的燃油管理操作，每個系統限一次。
	void register_fuel_management(FuelManagementHandlers handlers);
	/// @brief 以正數頻率宣告固定更新速率，與週期宣告擇一。
	void update_rate_hz(std::uint32_t rate_hz);
	/// @brief 以奈秒時間區間宣告固定週期，與頻率宣告擇一。
	void update_period(SystemScheduledTime period);

private:
	struct State;

	/// @brief 將宣告介面連接到單一系統的建置狀態。
	explicit SystemSetup(State& state);
	/// @brief 儲存系統的讀取資料鍵及初值要求。
	void declare_read(const AircraftDataDescriptor& descriptor, InitialValueRequirement initial);
	/// @brief 儲存發布資料鍵與可選初值的副本。
	void declare_publication(const AircraftDataDescriptor& descriptor, const AircraftDataValue* initial);
	/// @brief 取得此飛行實例的遙測收集端，缺少時擲出錯誤。
	DebugTelemetrySink& debug_telemetry();

	State* state_;

	friend class SystemPipeline;
	friend struct RuntimeSystem;
};

/// @brief 建置和排程飛機系統，並提供已提交的資料快照。
class SystemPipeline final
{
public:
	/// @brief 依飛行起始設定及生成的系統目錄建置管線。
	explicit SystemPipeline(const FlightSetupContext& setup);
	/// @brief 依飛行起始設定及指定的系統工廠目錄建置管線。
	SystemPipeline(const FlightSetupContext& setup, std::vector<SystemEntry> catalog);
	~SystemPipeline();

	SystemPipeline(const SystemPipeline&) = delete;
	SystemPipeline& operator=(const SystemPipeline&) = delete;

	/// @brief 回傳已提交的飛機資料快照。
	AircraftDataSnapshot snapshot() const;
	/// @brief 以幀輸入與觀測推進至目標時間，回傳已提交的資料快照。
	AircraftDataSnapshot step(const SystemFrameInput& input);
	/// @brief 將指令同步送至對應識別碼的處理器，回報是否已處理。
	DispatchResult send(const Command& command);
	/// @brief 將損傷事件同步交給其區域擁有者，回報是否已處理。
	DispatchResult apply(const DamageEvent& event);
	/// @brief 同步向所有修復訂閱者派發事件並回傳訂閱數量。
	std::size_t apply(const RepairEvent& event);
	/// @brief 從燃油擁有者取得目前的飛行燃油狀態。
	FlightFuelState fuel_state() const;
	/// @brief 以公斤數設定機內燃油並提交更新後的燃油資料。
	void set_internal_fuel(double fuel_kg);
	/// @brief 以掛點、油量與位置更新外掛燃油，提交更新後的燃油資料。
	void set_external_fuel(const ExternalFuelInput& fuel);
	/// @brief 通知燃油擁有者開始新幀並設定是否抑制耗油。
	void begin_fuel_frame(bool suppress_consumption);
	/// @brief 取得管線持有的系統數量。
	std::size_t system_count() const;
	/// @brief 取得管線已完成推進的絕對模擬時間。
	SystemScheduledTime advanced_through() const;

private:
	struct Implementation;

	std::unique_ptr<Implementation> implementation_;
};

/// @brief 回傳由各系統入口建立的工廠目錄。
std::vector<SystemEntry> load_generated_system_catalog();
}
}
