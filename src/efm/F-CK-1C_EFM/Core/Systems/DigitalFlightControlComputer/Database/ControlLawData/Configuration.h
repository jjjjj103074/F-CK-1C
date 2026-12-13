#pragma once

#include <vector>

namespace Configuration
{
class Value;
}

namespace Core::Systems::Dflcc
{
/// @brief 操縱曲線節點，輸入與輸出座標範圍皆為 [-1, 1]。
struct ControlLawCurvePoint
{
	double input_normalized = 0.0; ///< 正規化操縱輸入，拉桿、右滾及左偏航為正。
	double output_normalized = 0.0; ///< 套用增益前的舵面位置需求。
};

/// @brief 單一操縱軸的曲線與增益設定。
struct AxisMappingConfiguration
{
	double gain = 0.0; ///< 有限且非負的曲線輸出增益。
	std::vector<ControlLawCurvePoint> curve; ///< 依輸入嚴格遞增的曲線節點，含雙端點及中立點。
};

/// @brief 俯仰、滾轉與偏航的直接映射設定。
struct DirectMappingConfiguration
{
	AxisMappingConfiguration pitch;
	AxisMappingConfiguration roll;
	AxisMappingConfiguration yaw;
};

/// @brief 控制律資料分區中的直接映射設定。
struct ControlLawConfiguration
{
	DirectMappingConfiguration direct_mapping;
};

// 設定載入器依輸出型別選用欄位轉換函式
/// @brief 驗證單軸的必填欄位、增益與曲線，填入映射設定。
/// @param value 單軸設定物件。
/// @param result 寫入的單軸曲線與增益。
void read_configuration(const ::Configuration::Value& value, AxisMappingConfiguration& result);

/// @brief 讀取俯仰、滾轉與偏航，逐軸驗證曲線及增益。
/// @param value 包含三個軸的設定物件。
/// @param result 寫入的三軸映射設定。
void read_configuration(const ::Configuration::Value& value, DirectMappingConfiguration& result);

/// @brief 讀取設定根物件中的直接映射設定並驗證內容。
/// @param value 控制律設定根物件。
/// @param result 寫入的控制律設定。
void read_configuration(const ::Configuration::Value& value, ControlLawConfiguration& result);
}
