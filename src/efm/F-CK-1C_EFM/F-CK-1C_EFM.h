#include "F-CK-1C_EFM_API.h"
#include "include/FM/wHumanCustomPhysicsAPI.h"

// EFMREF: DCS_CONTRACT - DCS 回呼的 C ABI 宣告，名稱與簽章由介面契約固定
extern "C"
{
	/// @brief 寫出最新機體軸合力（N）及質心作用點（m）。X 向前、Y 向上、Z 向右。
	F_CK_1C_EFM_API void ed_fm_add_local_force(double& x,
	                                           double& y,
	                                           double& z,
	                                           double& pos_x,
	                                           double& pos_y,
	                                           double& pos_z);
	/// @brief 世界座標軸合力（N）及作用點（m）的 DCS ABI 宣告。
	F_CK_1C_EFM_API void ed_fm_add_global_force(double& x,
	                                            double& y,
	                                            double& z,
	                                            double& pos_x,
	                                            double& pos_y,
	                                            double& pos_z);

	/// @brief 將機體軸分項力與作用點輸出清零，回傳 false 表示無分項。
	F_CK_1C_EFM_API bool ed_fm_add_local_force_component(double& x,
	                                                     double& y,
	                                                     double& z,
	                                                     double& pos_x,
	                                                     double& pos_y,
	                                                     double& pos_z);
	/// @brief 將世界座標軸分項力與作用點輸出清零，回傳 false 表示無分項。
	F_CK_1C_EFM_API bool ed_fm_add_global_force_component(double& x,
	                                                      double& y,
	                                                      double& z,
	                                                      double& pos_x,
	                                                      double& pos_y,
	                                                      double& pos_z);

	/// @brief 世界座標軸合力矩（N·m）的 DCS ABI 宣告。
	F_CK_1C_EFM_API void ed_fm_add_global_moment(double& x, double& y, double& z);
	/// @brief 將最新機體軸合力矩（N·m）寫入各軸輸出。
	F_CK_1C_EFM_API void ed_fm_add_local_moment(double& x, double& y, double& z);

	/// @brief 將機體軸分項力矩輸出清零，回傳 false 表示無分項。
	F_CK_1C_EFM_API bool ed_fm_add_local_moment_component(double& x, double& y, double& z);

	/// @brief 將世界座標軸分項力矩輸出清零，回傳 false 表示無分項。
	F_CK_1C_EFM_API bool ed_fm_add_global_moment_component(double& x, double& y, double& z);

	/// @brief 以 dt 秒的步長推進飛行模擬並發布輸出。
	F_CK_1C_EFM_API void ed_fm_simulate(double dt);

	/// @brief 接收海拔、大氣溫度、聲速、密度、氣壓及世界座標風速。
	F_CK_1C_EFM_API void ed_fm_set_atmosphere(double h, // 海拔高度
	                                          double t, // 大氣溫度
	                                          double a, // 聲速
	                                          double ro, // 大氣密度
	                                          double p, // 大氣壓力
	                                          double wind_vx, // 世界座標風速分量，包含紊流
	                                          double wind_vy, // 世界座標風速分量，包含紊流
	                                          double wind_vz // 世界座標風速分量，包含紊流
	);
	/// @brief 接收質量、機體軸質心位置及各軸轉動慣量。
	F_CK_1C_EFM_API void ed_fm_set_current_mass_state(double mass,
	                                                  double center_of_mass_x,
	                                                  double center_of_mass_y,
	                                                  double center_of_mass_z,
	                                                  double moment_of_inertia_x,
	                                                  double moment_of_inertia_y,
	                                                  double moment_of_inertia_z);
	/// @brief 接收世界座標中的位置、速度、加速度、角運動及姿態。
	F_CK_1C_EFM_API void ed_fm_set_current_state(double ax, // 世界座標線加速度分量
	                                             double ay, // 世界座標線加速度分量
	                                             double az, // 世界座標線加速度分量
	                                             double vx, // 世界座標線速度分量
	                                             double vy, // 世界座標線速度分量
	                                             double vz, // 世界座標線速度分量
	                                             double px, // 機體中心的世界座標分量
	                                             double py, // 機體中心的世界座標分量
	                                             double pz, // 機體中心的世界座標分量
	                                             double omegadotx, // 世界座標角加速度分量
	                                             double omegadoty, // 世界座標角加速度分量
	                                             double omegadotz, // 世界座標角加速度分量
	                                             double omegax, // 世界座標角速度分量
	                                             double omegay, // 世界座標角速度分量
	                                             double omegaz, // 世界座標角速度分量
	                                             double quaternion_x, // 世界座標姿態四元數分量
	                                             double quaternion_y, // 世界座標姿態四元數分量
	                                             double quaternion_z, // 世界座標姿態四元數分量
	                                             double quaternion_w // 世界座標姿態四元數分量
	);
	/// @brief 接收機體軸運動、風速及姿態與氣流角度。
	F_CK_1C_EFM_API void ed_fm_set_current_state_body_axis(double ax, // 機體座標線加速度分量
	                                                       double ay, // 機體座標線加速度分量
	                                                       double az, // 機體座標線加速度分量
	                                                       double vx, // 機體座標線速度分量
	                                                       double vy, // 機體座標線速度分量
	                                                       double vz, // 機體座標線速度分量
	                                                       double wind_vx, // 機體座標風速分量
	                                                       double wind_vy, // 機體座標風速分量
	                                                       double wind_vz, // 機體座標風速分量

	                                                       double omegadotx, // 機體座標角加速度分量
	                                                       double omegadoty, // 機體座標角加速度分量
	                                                       double omegadotz, // 機體座標角加速度分量
	                                                       double omegax, // 機體座標角速度分量
	                                                       double omegay, // 機體座標角速度分量
	                                                       double omegaz, // 機體座標角速度分量
	                                                       double yaw, // 弧度
	                                                       double pitch, // 弧度
	                                                       double roll, // 弧度
	                                                       double common_angle_of_attack, // 攻角（弧度）
	                                                       double common_angle_of_slide // 側滑角（弧度）
	);
	/// @brief 接收 DCS 指令識別碼與其數值，轉交有效的飛機指令。
	F_CK_1C_EFM_API void ed_fm_set_command(int command, float value);
	/// @brief 取出待回報的質量、位置與慣量差值，沒有差值時回傳 false。
	F_CK_1C_EFM_API bool ed_fm_change_mass(double& delta_mass,
	                                       double& delta_mass_pos_x,
	                                       double& delta_mass_pos_y,
	                                       double& delta_mass_pos_z,
	                                       double& delta_mass_moment_of_inertia_x,
	                                       double& delta_mass_moment_of_inertia_y,
	                                       double& delta_mass_moment_of_inertia_z);
	/// @brief 設定機內燃油質量（kg）。
	F_CK_1C_EFM_API void ed_fm_set_internal_fuel(double fuel);
	/// @brief 回傳機內燃油質量（kg）。
	F_CK_1C_EFM_API double ed_fm_get_internal_fuel();
	/// @brief 以掛點索引、燃油質量（kg）及機體軸位置（m）更新外掛燃油。
	F_CK_1C_EFM_API void ed_fm_set_external_fuel(int station, double fuel, double x, double y, double z);
	/// @brief 回傳外掛燃油總質量（kg）。
	F_CK_1C_EFM_API double ed_fm_get_external_fuel();

	/// @brief 依最新飛行輸出填寫長度為 size 的 DCS 動畫參數緩衝區。
	F_CK_1C_EFM_API void ed_fm_set_draw_args(EdDrawArgument* drawargs, size_t size);
	/// @brief 使用 DCS 提供的組態路徑確保接入層已初始化並記錄呼叫。
	F_CK_1C_EFM_API void ed_fm_configure(const char* cfg_path);

	/// @brief 依 DCS 查詢索引回傳最新輸出，缺少快照時回傳 0。
	F_CK_1C_EFM_API double ed_fm_get_param(unsigned index);

	/// @brief 啟動地面冷車飛行。
	F_CK_1C_EFM_API void ed_fm_cold_start();
	/// @brief 啟動地面熱車飛行。
	F_CK_1C_EFM_API void ed_fm_hot_start();
	/// @brief 啟動空中熱車飛行。
	F_CK_1C_EFM_API void ed_fm_hot_start_in_air();

	/// @brief 回傳是否啟用 DCS 舊式除錯資訊。
	F_CK_1C_EFM_API bool ed_fm_enable_debug_info();
	/// @brief 緩衝區可寫時輸出空字串，固定回傳 0，忽略 level。
	F_CK_1C_EFM_API size_t ed_fm_debug_watch(int level, char* buffer, size_t maxlen);
	/// @brief 接收輪位索引及 DCS 懸吊樣本。
	F_CK_1C_EFM_API void ed_fm_suspension_feedback(int idx, const ed_fm_suspension_info* info);

	/// @brief 取出待回報事件至 out，成功取出時回傳 true。
	F_CK_1C_EFM_API bool ed_fm_pop_simulation_event(ed_fm_simulation_event& out);
	/// @brief 驗證 DCS 事件並更新有效的彈射階段。現行接入層回傳 false。
	F_CK_1C_EFM_API bool ed_fm_push_simulation_event(const ed_fm_simulation_event& in);
};
