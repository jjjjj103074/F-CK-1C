#pragma once

#include "../../Core/Contracts/FrameContracts.h"
#include "../../include/FM/wHumanCustomPhysicsAPI.h"
#include "DcsCommandRouter.h"

#include <cstddef>

namespace DcsBridge
{
namespace Internal
{
class EfmEventReporter;

struct CommandCallbackSample
{
	int command_id = 0;
	float value = 0.0F;
	const DcsCommandMapping& mapping;
};

/// @brief 判斷以秒表示的畫面步長是否為有限正數。
bool is_valid_frame_dt(double dt_s) noexcept;
/// @brief 驗證大氣及世界座標風速的有限性，並回報第一個無效欄位。
bool validate_atmosphere_input(const Core::AtmosphereInput& input, EfmEventReporter& reporter);
/// @brief 驗證地表高度與世界座標法向量的有限性，並回報第一個無效欄位。
bool validate_surface_input(const Core::SurfaceInput& input, EfmEventReporter& reporter);
/// @brief 驗證質量、機體座標重心及慣性矩的有限性，並回報第一個無效欄位。
bool validate_mass_input(const Core::MassStateInput& input, EfmEventReporter& reporter);
/// @brief 驗證世界座標運動與姿態四元數的有限性，並回報第一個無效欄位。
bool validate_world_kinematics_input(const Core::WorldKinematicsInput& input, EfmEventReporter& reporter);
/// @brief 驗證機體座標運動與姿態數值的有限性，並回報第一個無效欄位。
bool validate_body_kinematics_input(const Core::BodyKinematicsInput& input, EfmEventReporter& reporter);
/// @brief 驗證機內油量（公斤）為有限值，無效時記錄拒絕原因。
bool validate_internal_fuel_input(double fuel_kg, EfmEventReporter& reporter);
/// @brief 驗證外掛油量與機體座標位置的有限性，並回報第一個無效欄位。
bool validate_external_fuel_input(const Core::ExternalFuelInput& input, EfmEventReporter& reporter);
/// @brief 驗證補充油量（公斤）為有限值，無效時記錄拒絕原因。
bool validate_refueling_fuel_input(double fuel_kg, EfmEventReporter& reporter);
/// @brief 驗證完整度是介於 0 與 1 的有限值，無效時記錄拒絕原因。
bool validate_damage_input(double integrity, EfmEventReporter& reporter);
/// @brief 判斷 DCS 命令映射結果是否可派送，並記錄未知命令、無效輸入或繫結錯誤。
bool validate_command_mapping(const CommandCallbackSample& sample, EfmEventReporter& reporter);
/// @brief 驗證彈射事件的階段值為有限數；其他類型的事件直接通過。
bool validate_simulation_event_input(const ed_fm_simulation_event& event, EfmEventReporter& reporter);
/// @brief 驗證懸吊輪位、回饋指標及數值欄位，無效時記錄拒絕原因。
bool validate_suspension_feedback(int index, const ed_fm_suspension_info* info, EfmEventReporter& reporter);
/// @brief 驗證動畫引數緩衝區的指標與元素數量，容量不足或指標無效時記錄錯誤。
bool validate_draw_args_buffer(const EdDrawArgument* draw_args, std::size_t size, EfmEventReporter& reporter);
/// @brief 回傳能涵蓋模組最高動畫引數索引的最小緩衝區元素數。
std::size_t required_draw_arg_count();
}
}
