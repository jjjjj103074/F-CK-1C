#pragma once

#include "FuelModel.h"
#include "../System.h"
#include "../../Contracts/AircraftData.h"

namespace Core
{
namespace Systems
{
class Fuel final : public System
{
public:
	/// @brief 依飛行初始資料設定機內燃油與各掛點的外掛燃油。
	explicit Fuel(const FlightFuelState& initial = {});

	/// @brief 登錄燃油資料交換與燃油管理介面。
	void setup(SystemSetup& setup) override;
	/// @brief 依系統步長處理輸入的燃油需求，發布更新後的油量資料。
	void step(const SystemStepContext& context, const AircraftDataView& aircraft, SystemResult& result) override;

	/// @brief 依需求流率與秒數步進燃油模型，回傳更新後的燃油資料。
	const FuelData& step(const FuelDemand& demand, double dt_s);
	/// @brief 清除本幀耗油量。suppress_consumption 為真時只追蹤需求流率。
	void begin_frame(bool suppress_consumption);
	/// @brief 將機內燃油量設為給定的公斤數並更新輸出。
	void set_internal_fuel(double fuel_kg);
	/// @brief 依掛點覆寫外掛燃油與位置，油量非正時移除此掛點。
	void set_external_fuel(const ::Systems::ExternalFuelState& fuel);
	/// @brief 取得機內燃油量，單位為公斤。
	double internal_fuel_kg() const;
	/// @brief 取得所有掛點的外掛燃油總量，單位為公斤。
	double external_fuel_kg() const;
	/// @brief 取得包含掛點資料的完整燃油模型狀態。
	const ::Systems::FuelSystem& state() const;
	/// @brief 取得目前發布的燃油總量、需求流率與本幀耗油量。
	const FuelData& data() const;

private:
	/// @brief 彙整機內油量與逐掛點燃油，供燃油管理介面查詢。
	FlightFuelState management_state() const;
	/// @brief 依耗油開關處理流率與步長，回傳更新後的燃油資料。
	const FuelData& update(const FuelDemand& demand, double dt_s);
	/// @brief 將燃油模型的油量、流率與耗油量彙整至輸出。
	void refresh_data();

	::Systems::FuelSystem fuel_;
	FuelData data_;
	bool consumption_suppressed_ = false;
};
}
}
