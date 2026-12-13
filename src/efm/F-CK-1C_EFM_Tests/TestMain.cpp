#include "TestHarness.h"
#include "Common/Configuration/Configuration.h"

#include <iostream>

/// @brief 驗證數值限制、換算、內插及路徑工具
void run_common_tests(Tests::Context& context);
/// @brief 驗證 DCS ABI 的錯誤隔離、初始化失敗與停用回呼的回傳值
void run_abi_boundary_tests(Tests::Context& context);
/// @brief 驗證 DCS 輸入邊界的數值、指標與拒絕原因
void run_boundary_validator_tests(Tests::Context& context);
/// @brief 驗證橋接情境的輸入、輸出與飛行生命週期
void run_bridge_context_tests(Tests::Context& context);
/// @brief 驗證航艦彈射階段、發射門檻與模擬事件
void run_carrier_bridge_tests(Tests::Context& context);
/// @brief 驗證座艙參數讀寫、有效性與對外輸出
void run_cockpit_bridge_tests(Tests::Context& context);
/// @brief 驗證座艙快照欄位及參數缺失與恢復事件
void run_cockpit_snapshot_exporter_tests(Tests::Context& context);
/// @brief 驗證氣動條件、主要力與輔助力矩
void run_aerodynamics_physics_tests(Tests::Context& context);
/// @brief 驗證 DCS 命令的路由分類與原始負載
void run_dcs_command_router_tests(Tests::Context& context);
/// @brief 驗證 DCS 機體軸分量與角速度及角加速度欄位的對應
void run_dcs_kinematics_adapter_tests(Tests::Context& context);
/// @brief 驗證 DCS 損傷元件的區域與區段映射
void run_dcs_damage_mapper_tests(Tests::Context& context);
/// @brief 驗證除錯 CSV 的重採樣資料、格式及檔案生命週期
void run_debug_csv_writer_tests(Tests::Context& context);
/// @brief 驗證除錯指示器的座艙欄位映射與更新條件
void run_debug_indicator_exporter_tests(Tests::Context& context);
/// @brief 驗證除錯遙測的通道、重採樣、錯誤歸屬及條件門控
void run_debug_telemetry_hub_tests(Tests::Context& context);
/// @brief 驗證 DCS 參數與繪圖引數的欄位映射及限幅
void run_output_adapter_tests(Tests::Context& context);
/// @brief 驗證襟翼模式、自動排程與機身裝置位置
void run_airframe_device_system_tests(Tests::Context& context);
/// @brief 驗證發動機控制、加力與油門訊號讀取
void run_engine_system_tests(Tests::Context& context);
/// @brief 驗證事件記錄格式、旋轉、並行寫入與診斷
void run_event_log_tests(Tests::Context& context);
/// @brief 驗證各類 DCS 輸入的逐幀快照、更新狀態與並行讀寫
void run_frame_input_collector_tests(Tests::Context& context);
/// @brief 驗證舵面需求換算、致動器限制及更新頻率
void run_flight_control_actuation_system_tests(Tests::Context& context);
/// @brief 驗證飛控內部排程、精確計時與供電門控
void run_digital_flight_control_executive_tests(Tests::Context& context);
/// @brief 核對各模型的正式設定與無效設定的拒絕條件
void run_configuration_ownership_tests(Tests::Context& context);
/// @brief 驗證設定檔載入邊界與診斷保真
void run_configuration_loader_tests(Tests::Context& context);
/// @brief 驗證控制律對操縱輸入的映射、限幅與設定診斷
void run_control_laws_tests(Tests::Context& context);
/// @brief 驗證控制輸入的軸值、離散命令與油門通道選擇
void run_input_system_tests(Tests::Context& context);
/// @brief 驗證起落架收放、轉向、煞車與損傷修復
void run_landing_gear_system_tests(Tests::Context& context);
/// @brief 驗證燃油消耗、外油切換及其質量和慣性變化
void run_mass_delta_tests(Tests::Context& context);
/// @brief 驗證逐幀輸出快照與質量變化佇列的生命週期及並行存取
void run_output_store_tests(Tests::Context& context);
/// @brief 驗證 DCS 參數索引和核心輸出欄位的對應
void run_param_export_tests(Tests::Context& context);
/// @brief 驗證推力切斷測試命令
void run_propulsion_diagnostics_tests(Tests::Context& context);
/// @brief 驗證管線排程的週期、補跑與時間邊界
void run_phase_four_system_timing_tests(Tests::Context& context);
/// @brief 驗證模擬力與力矩、地面回饋來源及執行錯誤歸屬
void run_simulation_model_tests(Tests::Context& context);
/// @brief 驗證逐幀狀態 CSV 的欄位、佇列及檔案生命週期
void run_state_csv_writer_tests(Tests::Context& context);
/// @brief 驗證懸吊回饋值與 DCS 回呼索引的對應
void run_suspension_feedback_tests(Tests::Context& context);
/// @brief 驗證管線資料契約、發布權限與快照一致性
void run_system_pipeline_data_tests(Tests::Context& context);
/// @brief 驗證命令、燃油、損傷與修復處理器的註冊及派送
void run_system_pipeline_handler_tests(Tests::Context& context);

namespace
{
/// @brief 以專案 FM 目錄初始化原生測試設定，將診斷寫入標準錯誤串流
void initialize_configuration()
{
	Configuration::initialize("FM",
	                          [](const Configuration::Diagnostic& diagnostic)
	                          {
		                          std::cerr << diagnostic.message() << '\n';
	                          });
}
}

/// @brief 執行各原生測試套件並回傳整體測試結果
int main()
{
	// 建立各測試套件共用的設定與驗證紀錄
	initialize_configuration();
	Tests::Context context;

	// 執行會替換設定位置的載入與控制律測試
	run_configuration_loader_tests(context);
	run_control_laws_tests(context);

	// 恢復專案設定後驗證通用工具與 ABI 邊界
	initialize_configuration();
	run_common_tests(context);
	run_abi_boundary_tests(context);

	// 恢復專案設定後驗證 DCS 邊界與橋接生命週期
	initialize_configuration();
	run_boundary_validator_tests(context);
	run_bridge_context_tests(context);

	// 以專案設定執行其餘測試套件
	initialize_configuration();
	run_carrier_bridge_tests(context);
	run_cockpit_bridge_tests(context);
	run_cockpit_snapshot_exporter_tests(context);
	run_aerodynamics_physics_tests(context);
	run_airframe_device_system_tests(context);
	run_input_system_tests(context);
	run_landing_gear_system_tests(context);
	run_dcs_command_router_tests(context);
	run_dcs_kinematics_adapter_tests(context);
	run_dcs_damage_mapper_tests(context);
	run_debug_csv_writer_tests(context);
	run_debug_indicator_exporter_tests(context);
	run_debug_telemetry_hub_tests(context);
	run_output_adapter_tests(context);
	run_mass_delta_tests(context);
	run_output_store_tests(context);
	run_param_export_tests(context);
	run_propulsion_diagnostics_tests(context);
	run_phase_four_system_timing_tests(context);
	run_simulation_model_tests(context);
	run_state_csv_writer_tests(context);
	run_suspension_feedback_tests(context);
	run_engine_system_tests(context);
	run_event_log_tests(context);
	run_frame_input_collector_tests(context);
	run_flight_control_actuation_system_tests(context);
	run_digital_flight_control_executive_tests(context);
	run_configuration_ownership_tests(context);
	run_system_pipeline_data_tests(context);
	run_system_pipeline_handler_tests(context);

	return context.finish(); // 以斷言結果決定結束碼
}
