#pragma once

#include "Common/Vec3.h"

#include <algorithm>
#include <map>

namespace Systems
{
struct ExternalFuelState
{
	int station = 0;
	double fuel_kg = 0.0;
	Common::Vec3 position_body_m;
};

struct FuelSystem
{
	double internal_fuel_kg = 0.0;
	double external_fuel_kg = 0.0;
	double total_fuel_flow_kg_s = 0.0;
	double frame_consumed_mass_kg = 0.0;
	std::map<int, ExternalFuelState> external_fuel_by_station;
};

/// @brief 依掛點順序扣除外掛燃油，回傳實際扣除的公斤數。
inline double consume_external_fuel(FuelSystem& fuel, double requested_kg)
{
	double remaining_kg = requested_kg;
	for (auto station = fuel.external_fuel_by_station.begin();
	     station != fuel.external_fuel_by_station.end() && remaining_kg > 0.0;)
	{
		// 扣除該掛點可提供的油量
		const double consumed_kg = (std::min)(remaining_kg, station->second.fuel_kg);
		station->second.fuel_kg -= consumed_kg;
		fuel.external_fuel_kg -= consumed_kg;
		remaining_kg -= consumed_kg;

		// 移除已耗盡的掛點
		if (station->second.fuel_kg <= 0.0)
		{
			station = fuel.external_fuel_by_station.erase(station);
		}
		else
		{
			++station;
		}
	}
	return requested_kg - remaining_kg;
}

/// @brief 由機內燃油供應需求，回傳實際扣除的公斤數。
inline double consume_internal_fuel(FuelSystem& fuel, double requested_kg)
{
	const double consumed_kg = (std::min)(requested_kg, fuel.internal_fuel_kg);
	fuel.internal_fuel_kg -= consumed_kg;
	return consumed_kg;
}

/// @brief 依流率和步長計算耗油需求，按外掛優先順序扣除燃油。
inline void consume_fuel(FuelSystem& fuel, double flow_rate_kg_s, double dt_s)
{
	// 記錄需求流率並換算為質量
	fuel.total_fuel_flow_kg_s = flow_rate_kg_s;
	const double requested_kg = flow_rate_kg_s * dt_s;

	// 分配外掛與機內燃油的實際用量
	const double external_consumed_kg = consume_external_fuel(fuel, requested_kg);
	const double internal_consumed_kg = consume_internal_fuel(fuel, requested_kg - external_consumed_kg);
	fuel.frame_consumed_mass_kg += external_consumed_kg + internal_consumed_kg;
}

/// @brief 套用燃油需求流率與步長，扣除油量並累計耗油量。
inline void apply_fuel_demand(FuelSystem& fuel, double flow_rate_kg_s, double dt_s)
{
	consume_fuel(fuel, flow_rate_kg_s, dt_s);
}

/// @brief 記錄公斤每秒的需求流率，維持各油箱存量。
inline void record_fuel_demand_without_consumption(FuelSystem& fuel, double flow_rate_kg_s)
{
	fuel.total_fuel_flow_kg_s = flow_rate_kg_s;
}

/// @brief 設定機內燃油量，單位為公斤。
inline void set_internal_fuel(FuelSystem& fuel, double fuel_kg)
{
	fuel.internal_fuel_kg = fuel_kg;
}

/// @brief 取得機內燃油量，單位為公斤。
inline double get_internal_fuel_kg(const FuelSystem& fuel)
{
	return fuel.internal_fuel_kg;
}

/// @brief 設定指定掛點的燃油資料並重算外掛燃油總量。
inline void set_external_fuel(FuelSystem& fuel, const ExternalFuelState& external)
{
	// 依油量保留或移除掛點
	if (external.fuel_kg > 0.0)
	{
		fuel.external_fuel_by_station[external.station] = external;
	}
	else
	{
		fuel.external_fuel_by_station.erase(external.station);
	}

	// 重算外掛燃油總量
	fuel.external_fuel_kg = 0.0;
	for (const auto& station : fuel.external_fuel_by_station)
	{
		fuel.external_fuel_kg += station.second.fuel_kg;
	}
}

/// @brief 取得外掛燃油總量，單位為公斤。
inline double get_external_fuel_kg(const FuelSystem& fuel)
{
	return fuel.external_fuel_kg;
}

}
