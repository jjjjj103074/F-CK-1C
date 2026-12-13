#pragma once

#include "LandingGearConfig.h"
#include "LandingGearModel.h"
#include "SuspensionFeedback.h"
#include "../System.h"
#include "../../Contracts/AircraftData.h"

namespace Core
{
namespace Systems
{
/// @brief 起落架更新使用的空速、地速、步長、離地高度與偏航輸入。
struct LandingGearFrameInput
{
	double true_airspeed_mps = 0.0;
	double ground_speed_mps = 0.0;
	double dt_s = 0.0;
	double altitude_agl_m = 0.0;
	double yaw_input_normalized = 0.0;
};

class LandingGear final : public System
{
public:
	/// @brief 驗證輪胎半徑設定，依飛行起始位置初始化起落架。
	LandingGear(StartMode start_mode, const LandingGearConfig& config);

	/// @brief 在系統設定介面登錄起落架資料交換與事件處理。
	void setup(SystemSetup& setup) override;
	/// @brief 以步長、飛機觀測及懸吊回饋更新起落架，在輸出介面發布結果。
	void step(const SystemStepContext& context, const AircraftDataView& aircraft, SystemResult& result) override;

	/// @brief 依空速、地速、離地高度與偏航輸入推進起落架並回傳更新後的資料。
	const LandingGearData& step(const LandingGearFrameInput& input);
	/// @brief 套用幀輸入中各輪已收到的懸吊壓縮與受力。
	void apply_suspension_feedback(const FrameInput& input);
	/// @brief 由起落架位置與受重輪位判定是否在地面，更新輸出。
	void update_on_ground();
	/// @brief 依指令調整起落架手柄、輪煞車或鼻輪轉向。
	void handle_command(const Command& command);
	/// @brief 更新損傷事件指定的起落架段完整度。
	void apply_damage(const DamageEvent& event);
	/// @brief 收到修復事件時恢復各起落架段完整度。
	void repair(const RepairEvent& event);

	/// @brief 取得最近彙整的起落架輸出。
	const LandingGearData& data() const;
	/// @brief 取得起落架位置、手柄和輪位模型狀態。
	const ::Systems::LandingGearSystemState& device_state() const;
	/// @brief 取得各輪的懸吊回饋與地面狀態。
	const SuspensionFeedbackState& suspension_state() const;

private:
	/// @brief 在設定介面登錄起落架指令、損傷與修復處理。
	void register_handlers(SystemSetup& setup);
	/// @brief 彙整起落架、輪位與受重狀態，依完整度縮放轉向和煞車。
	void refresh_data();

	::Systems::LandingGearSystemState landing_gear_;
	SuspensionFeedbackState suspension_;
	std::array<double, kFrameSuspensionWheelCount> wheel_radius_m_;
	std::array<double, kLandingGearDamageSegmentCount> integrity_;
	LandingGearData data_;
};

/// @brief 驗證輪胎半徑設定，回傳保存設定副本的起落架目錄項目。
SystemEntry make_landing_gear_system_entry(const LandingGearConfig& config);
}
}
