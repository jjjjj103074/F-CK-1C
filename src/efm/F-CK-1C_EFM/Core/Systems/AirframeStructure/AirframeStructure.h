#pragma once

#include "../System.h"
#include "../../Contracts/AircraftData.h"
#include "Common/SegmentedIntegrity.h"

namespace Core
{
namespace Systems
{
/// @brief 維護左右翼與尾翼的分段完整度及其合併輸出。
class AirframeStructure final : public System
{
public:
	/// @brief 在系統設定介面登錄完整度輸出與損傷、修復處理。
	void setup(SystemSetup& setup) override;
	/// @brief 將保存的完整度寫入本步輸出。步進時間與飛機資料未使用。
	void step(const SystemStepContext& context, const AircraftDataView& aircraft, SystemResult& result) override;

	/// @brief 依事件的區域、段索引與完整度更新結構損傷。
	void apply_damage(const DamageEvent& event);
	/// @brief 收到修復事件時將所有段的完整度恢復為 1。
	void repair(const RepairEvent& event);
	/// @brief 取得各區完整度的合併輸出。
	const AirframeIntegrity& integrity() const;

private:
	/// @brief 將左右翼與尾翼的完整度彙整至輸出狀態。
	void refresh_integrity();

	Common::SegmentedIntegrity<kWingDamageSegmentCount> left_wing_;
	Common::SegmentedIntegrity<kWingDamageSegmentCount> right_wing_;
	Common::SegmentedIntegrity<kTailDamageSegmentCount> tail_;
	AirframeIntegrity integrity_;
};
}
}
