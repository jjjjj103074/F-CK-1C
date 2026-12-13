#include "AirframeStructure.h"

#include "../SystemPipeline.h"
#include "../SystemUpdateRates.h"

namespace Core
{
namespace Systems
{
void AirframeStructure::setup(SystemSetup& setup)
{
	// 設定結構狀態的發布頻率與初值
	setup.update_rate_hz(kProjectDefinedFallbackUpdateRateHz);
	setup.publish(AircraftDataKeys::kAirframeIntegrity, integrity_);

	// 登錄機翼與尾翼的損傷處理
	setup.register_damage_handler(DamageArea::LeftWing,
	                              [this](const SystemActionContext&, const DamageEvent& event)
	                              {
		                              apply_damage(event);
	                              });
	setup.register_damage_handler(DamageArea::RightWing,
	                              [this](const SystemActionContext&, const DamageEvent& event)
	                              {
		                              apply_damage(event);
	                              });
	setup.register_damage_handler(DamageArea::Tail,
	                              [this](const SystemActionContext&, const DamageEvent& event)
	                              {
		                              apply_damage(event);
	                              });

	// 登錄整機修復處理
	setup.register_repair_handler(
	    [this](const SystemActionContext&, const RepairEvent& event)
	    {
		    repair(event);
	    });
}

void AirframeStructure::step(const SystemStepContext& context, const AircraftDataView& aircraft, SystemResult& result)
{
	(void)context;
	(void)aircraft;
	result.publish(AircraftDataKeys::kAirframeIntegrity, integrity_);
}

void AirframeStructure::apply_damage(const DamageEvent& event)
{
	// 依損傷區域更新對應段的完整度
	switch (event.area)
	{
	case DamageArea::LeftWing:
		left_wing_.apply(event.segment, event.integrity);
		break;
	case DamageArea::RightWing:
		right_wing_.apply(event.segment, event.integrity);
		break;
	case DamageArea::Tail:
		tail_.apply(event.segment, event.integrity);
		break;
	default:
		return;
	}

	// 更新各區完整度的合併輸出
	refresh_integrity();
}

void AirframeStructure::repair(const RepairEvent& event)
{
	(void)event;
	// 恢復機翼與尾翼各段的完整度
	left_wing_.reset();
	right_wing_.reset();
	tail_.reset();

	// 同步修復後的完整度輸出
	refresh_integrity();
}

void AirframeStructure::refresh_integrity()
{
	integrity_ = { left_wing_.value(), right_wing_.value(), tail_.value() };
}

const AirframeIntegrity& AirframeStructure::integrity() const
{
	return integrity_;
}
}
}
