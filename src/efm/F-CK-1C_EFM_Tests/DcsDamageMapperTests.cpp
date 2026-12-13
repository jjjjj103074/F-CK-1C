#include "TestHarness.h"

#include "DcsBridge/Internal/DcsDamageMapper.h"
#include "DcsIds/DamageIds.h"

namespace
{
constexpr double kTolerance = 1e-9;
constexpr int kDcsNoseWheelDamageElement = 83;
constexpr int kDcsLeftWheelDamageElement = 84;
constexpr int kDcsRightWheelDamageElement = 85;

struct ExpectedDamage
{
	int element = 0;
	Core::DamageArea area = Core::DamageArea::LeftWing;
	std::size_t segment = 0;
};

/// @brief 確認指定損傷元件映射至預期區域及區段，並保留完整度。
void expect_damage_mapping(Tests::Context& context, const ExpectedDamage& expected)
{
	const DcsBridge::DcsDamageMapping mapping = DcsBridge::map_damage(expected.element, 0.35);
	TEST_EXPECT(context, mapping.mapped);
	TEST_EXPECT(context, mapping.event.area == expected.area);
	TEST_EXPECT(context, mapping.event.segment == expected.segment);
	TEST_EXPECT_NEAR(context, mapping.event.integrity, 0.35, kTolerance);
}

/// @brief 按元件陣列順序核對同區域各區段的損傷映射。
template <std::size_t Size>
void expect_area_mappings(Tests::Context& context, const int (&elements)[Size], Core::DamageArea area)
{
	for (std::size_t segment = 0; segment < Size; ++segment)
	{
		expect_damage_mapping(context, { elements[segment], area, segment });
	}
}
}

void run_dcs_damage_mapper_tests(Tests::Context& context)
{
	// 核對按區域與區段排列的損傷映射
	expect_area_mappings(context, DcsIds::Damage::LeftWing, Core::DamageArea::LeftWing);
	expect_area_mappings(context, DcsIds::Damage::RightWing, Core::DamageArea::RightWing);
	expect_area_mappings(context, DcsIds::Damage::Tail, Core::DamageArea::Tail);
	expect_area_mappings(context, DcsIds::Damage::LeftEngine, Core::DamageArea::LeftEngine);
	expect_area_mappings(context, DcsIds::Damage::RightEngine, Core::DamageArea::RightEngine);

	// 核對前輪與兩個主輪的固定元件代號
	expect_damage_mapping(context,
	                      { kDcsNoseWheelDamageElement,
	                        Core::DamageArea::LandingGear,
	                        Core::landing_gear_segment_index(Core::LandingGearDamageSegment::Nose) });
	expect_damage_mapping(context,
	                      { kDcsLeftWheelDamageElement,
	                        Core::DamageArea::LandingGear,
	                        Core::landing_gear_segment_index(Core::LandingGearDamageSegment::LeftMain) });
	expect_damage_mapping(context,
	                      { kDcsRightWheelDamageElement,
	                        Core::DamageArea::LandingGear,
	                        Core::landing_gear_segment_index(Core::LandingGearDamageSegment::RightMain) });

	// 確認未知代號沒有損傷映射
	TEST_EXPECT(context, !DcsBridge::map_damage(-1, 0.5).mapped);
}
