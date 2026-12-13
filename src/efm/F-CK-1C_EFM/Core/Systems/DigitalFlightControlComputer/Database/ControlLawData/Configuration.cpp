#include "Configuration.h"

#include "Common/Configuration/ConfigurationTools.h"

#include <cmath>

namespace Core::Systems::Dflcc
{
void read_configuration(const ::Configuration::Value& value, AxisMappingConfiguration& result)
{
	// 驗證單軸設定欄位
	value.object({ "gain", "curve" });

	// 讀取並驗證曲線輸出增益
	const auto gain = value.member("gain");
	result.gain = gain.number();
	gain.require(result.gain >= 0.0, "gain 必須非負");

	// 驗證曲線節點數
	const auto curve = value.member("curve");
	const auto count = curve.array_size();
	curve.require(count >= 3, "curve 至少需要三個節點");

	// 準備曲線資料
	result.curve.clear();
	result.curve.reserve(count);
	double previous_input = -2.0;
	bool has_neutral = false;

	// 逐點驗證並保存曲線
	for (std::size_t index = 0; index < count; ++index)
	{
		// 讀取節點的輸入與輸出座標
		const auto point = curve.element(index);
		point.require(point.array_size() == 2, "節點必須為 [輸入, 輸出] 兩個數值");
		const auto input = point.element(0);
		const auto output = point.element(1);
		const double x = input.number();
		const double y = output.number();

		// 驗證座標範圍與輸入順序
		input.require(std::abs(x) <= 1.0, "輸入座標必須位於 [-1, 1]");
		output.require(std::abs(y) <= 1.0, "輸出座標必須位於 [-1, 1]");
		input.require(x > previous_input, "輸入座標必須嚴格遞增");

		// 驗證操縱方向與中立輸出
		output.require((x <= 0.0 || y >= 0.0) && (x >= 0.0 || y <= 0.0), "曲線不得反轉操縱方向");
		output.require(x != 0.0 || y == 0.0, "中立輸入必須對應中立輸出");

		// 驗證曲線首尾輸入端點
		input.require(index != 0 || x == -1.0, "第一個輸入端點必須為 -1");
		input.require(index + 1 != count || x == 1.0, "最後一個輸入端點必須為 1");

		// 保存已驗證的節點
		has_neutral = has_neutral || x == 0.0;
		previous_input = x;
		result.curve.push_back({ x, y });
	}

	// 確認曲線包含中立節點 [0, 0]
	curve.require(has_neutral, "曲線必須包含 [0, 0]");
}

void read_configuration(const ::Configuration::Value& value, DirectMappingConfiguration& result)
{
	// 驗證三軸設定欄位
	value.object({ "pitch", "roll", "yaw" });

	// 讀取各軸的映射設定
	read_configuration(value.member("pitch"), result.pitch);
	read_configuration(value.member("roll"), result.roll);
	read_configuration(value.member("yaw"), result.yaw);
}

void read_configuration(const ::Configuration::Value& value, ControlLawConfiguration& result)
{
	// 驗證控制律設定欄位
	value.object({ "direct_mapping" });

	// 讀取直接映射設定
	read_configuration(value.member("direct_mapping"), result.direct_mapping);
}
}
