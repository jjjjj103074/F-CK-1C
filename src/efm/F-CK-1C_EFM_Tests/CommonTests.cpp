#include "TestHarness.h"

#include "Common/Actuator.h"
#include "Common/Clamp.h"
#include "Common/CommandValue.h"
#include "Common/Interpolation.h"
#include "Common/PathUtils.h"
#include "Common/Table.h"
#include "Common/Units.h"

#include <limits>
#include <string>

namespace
{
constexpr double kTolerance = 1e-9;
constexpr double kNegativeScale = -2.0;
constexpr double kPositiveScale = 3.0;
constexpr double kDefaultPressedValue = 0.75;
constexpr double kCustomPressThreshold = 0.8;

/// @brief 回傳指定輸入與兩側比例是否觸發縮放的定義域錯誤。
bool rescale_throws(double input, double minimum, double maximum)
{
	try
	{
		(void)Common::rescale(input, minimum, maximum);
	}
	catch (const std::domain_error&)
	{
		return true;
	}
	return false;
}

/// @brief 驗證限幅保留區間內的數值，並截斷兩端越界值。
void test_clamp(Tests::Context& context)
{
	TEST_EXPECT_NEAR(context, Common::limit(-2.0, -1.0, 1.0), -1.0, kTolerance);
	TEST_EXPECT_NEAR(context, Common::limit(0.25, -1.0, 1.0), 0.25, kTolerance);
	TEST_EXPECT_NEAR(context, Common::limit(2.0, -1.0, 1.0), 1.0, kTolerance);
}

/// @brief 驗證致動器每步遵守正負增量限制，抵達目標時不越過。
void test_actuator(Tests::Context& context)
{
	TEST_EXPECT_NEAR(context, Common::actuator(0.0, { 1.0, -0.2, 0.2 }), 0.2, kTolerance);
	TEST_EXPECT_NEAR(context, Common::actuator(1.0, { 0.0, -0.2, 0.2 }), 0.8, kTolerance);
	TEST_EXPECT_NEAR(context, Common::actuator(0.9, { 1.0, -0.2, 0.2 }), 1.0, kTolerance);
}

/// @brief 驗證角度與弧度的雙向換算。
void test_units(Tests::Context& context)
{
	TEST_EXPECT_NEAR(context, Common::deg(Common::kPi), 180.0, kTolerance);
	TEST_EXPECT_NEAR(context, Common::rad(180.0), Common::kPi, kTolerance);
}

/// @brief 驗證預設與指定門檻都以嚴格大於門檻判定按下。
void test_command_value_press_threshold(Tests::Context& context)
{
	TEST_EXPECT(context, Common::command_value_is_pressed(kDefaultPressedValue));
	TEST_EXPECT(context, !Common::command_value_is_pressed(kDefaultPressedValue, kCustomPressThreshold));
	TEST_EXPECT(context, !Common::command_value_is_pressed(kCustomPressThreshold, kCustomPressThreshold));
}

/// @brief 驗證正負方向採用各自的尺度，任何非有限參數都會遭拒。
void test_rescale_rejects_non_finite_values(Tests::Context& context)
{
	constexpr double invalid = std::numeric_limits<double>::quiet_NaN();
	TEST_EXPECT_NEAR(context, Common::rescale(-0.5, kNegativeScale, kPositiveScale), -1.0, kTolerance);
	TEST_EXPECT_NEAR(context, Common::rescale(0.5, kNegativeScale, kPositiveScale), 1.5, kTolerance);

	// 輪流將三個參數替換為非數值
	TEST_EXPECT(context, rescale_throws(invalid, kNegativeScale, kPositiveScale));
	TEST_EXPECT(context, rescale_throws(0.5, invalid, kPositiveScale));
	TEST_EXPECT(context, rescale_throws(0.5, kNegativeScale, invalid));
}

/// @brief 驗證線性內插、端點限幅與非數值輸入的結果。
void test_table_interpolation(Tests::Context& context)
{
	double x[] = { 0.0, 1.0, 2.0 };
	double values[] = { 0.0, 10.0, 20.0 };
	const Common::LinearTable table = { x, values, 3 };
	TEST_EXPECT_NEAR(context, Common::lerp(table, -1.0), 0.0, kTolerance);
	TEST_EXPECT_NEAR(context, Common::lerp(table, 0.5), 5.0, kTolerance);
	TEST_EXPECT_NEAR(context, Common::lerp(table, 3.0), 20.0, kTolerance);
	TEST_EXPECT_NEAR(context, Common::lerp(table, std::numeric_limits<double>::quiet_NaN()), 20.0, kTolerance);
}

/// @brief 驗證路徑拼接統一分隔符，並處理空目錄和缺少檔名。
void test_path_join(Tests::Context& context)
{
	TEST_EXPECT(context, Common::build_path({ "C:/DCS/Mods", "FM/config.lua" }) == "C:\\DCS\\Mods\\FM\\config.lua");
	TEST_EXPECT(context, Common::build_path({ ".", "FM/config.lua" }) == "FM\\config.lua");
	TEST_EXPECT(context, Common::build_path({ nullptr, "FM/config.lua" }) == "FM\\config.lua");
	TEST_EXPECT(context, Common::build_path({ "", "FM/config.lua" }) == "FM\\config.lua");
	TEST_EXPECT(context, Common::build_path({ "C:/DCS/Mods/", "FM/config.lua" }) == "C:\\DCS\\Mods\\FM\\config.lua");
	TEST_EXPECT(context, Common::build_path({ "C:\\DCS\\Mods\\", "FM/config.lua" }) == "C:\\DCS\\Mods\\FM\\config.lua");
	TEST_EXPECT(context, Common::build_path({ "C:/DCS/Mods", nullptr }) == "C:\\DCS\\Mods\\");
}

/// @brief 驗證長目錄經過路徑拼接後不會截斷。
void test_path_join_preserves_long_paths(Tests::Context& context)
{
	const std::string component(1200, 'x');
	const std::string root = "C:/" + component;
	const std::string path = Common::build_path({ root.c_str(), "FM/config.lua" });
	TEST_EXPECT(context, path == "C:\\" + component + "\\FM\\config.lua");
}

/// @brief 驗證父目錄在相對路徑與根目錄的取值方式，以及完整分段的尾碼比對。
void test_path_directory_rules(Tests::Context& context)
{
	std::string path = "C:/DCS/Mods/FM/config.lua";
	Common::path_dirname(path);
	TEST_EXPECT(context, path == "C:\\DCS\\Mods\\FM");
	path = "config.lua";
	Common::path_dirname(path);
	TEST_EXPECT(context, path == ".");
	path = "C:/config.lua";
	Common::path_dirname(path);
	TEST_EXPECT(context, path == "C:\\");
	path = "/config.lua";
	Common::path_dirname(path);
	TEST_EXPECT(context, path == "\\");
	path = "C:/DCS/Mods/";
	Common::path_dirname(path);
	TEST_EXPECT(context, path == "C:\\DCS");

	// 比較完整分段與部分字尾
	TEST_EXPECT(context, Common::path_has_component_suffix(path, "dcs"));
	TEST_EXPECT(context, !Common::path_has_component_suffix(path, "cs"));
}
}

void run_common_tests(Tests::Context& context)
{
	test_clamp(context);
	test_actuator(context);
	test_units(context);
	test_command_value_press_threshold(context);
	test_rescale_rejects_non_finite_values(context);
	test_table_interpolation(context);
	test_path_join(context);
	test_path_join_preserves_long_paths(context);
	test_path_directory_rules(context);
}
