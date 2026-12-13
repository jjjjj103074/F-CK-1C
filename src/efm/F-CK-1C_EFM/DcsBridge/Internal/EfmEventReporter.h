#pragma once

#include "CockpitParameterEvents.h"
#include "EventLog.h"
#include "OutputStore.h"
#include "../../Core/Contracts/Events.h"
#include "../../Core/Contracts/FrameContracts.h"

#include <cstddef>

namespace DcsBridge
{
namespace Internal
{
struct CallbackContext
{
	const char* name;
	const char* parameter_name = nullptr;
	long long parameter_value = 0;
};

/// @brief 將橋接回呼診斷格式化為事件日誌記錄，附加可取得的模擬時間。
class EfmEventReporter final
{
public:
	/// @brief 使用所給日誌寫入事件，並從所給輸出儲存區取得模擬時間。
	EfmEventReporter(EventLog& event_log, const OutputStore& output_store);

	/// @brief 記錄回呼及可選參數遭指定生命週期狀態拒絕。
	void log_callback_lifecycle_error(const CallbackContext& context, const char* state);
	/// @brief 依輸出儲存區狀態回報飛行尚未開始或已釋放。
	void log_unavailable_output(const CallbackContext& context);
	/// @brief 記錄不合法的模擬步長。
	void log_invalid_frame_dt(double dt_s);
	/// @brief 記錄指定回呼中無效的欄位數值。
	void log_invalid_numeric(const char* callback, const char* field, double value);
	/// @brief 記錄不在 [0, 1] 範圍內的損傷完整度。
	void log_damage_integrity_out_of_range(double integrity);
	/// @brief 依 DCS 命令識別碼累計未知命令警告，首次記錄按鍵值。
	void log_unknown_command(int command, float value);
	/// @brief 記錄命令繫結表有錯的原因及識別碼。
	void log_command_binding_error(const char* reason, int command);
	/// @brief 依 DCS 參數索引累計未映射參數的警告。
	void log_missing_param(unsigned index);
	/// @brief 記錄指定參數索引缺少的資料類別。
	void log_missing_param_data(unsigned index, const char* category);
	/// @brief 記錄指定回呼中的無效索引。
	void log_invalid_index(const char* callback, int index);
	/// @brief 記錄動畫緩衝區是否為空指標、實有容量與所需容量。
	void log_draw_args_buffer_error(bool null_pointer, std::size_t size, std::size_t required);
	/// @brief 逐筆記錄座艙參數的失效或恢復事件。
	void log_cockpit_parameter_events(const CockpitParameterEvents& events);
	/// @brief 記錄在既有輸出仍存在時要求啟動的模式。
	void log_repeated_start(Core::StartMode mode);
	/// @brief 依指定模式與初始模擬時間記錄飛行開始。
	void log_start(Core::StartMode mode, double simulation_time_s);
	/// @brief 記錄元件損傷回報、完整度與核心的無敵狀態。
	void log_damage(const Core::DamageApplyResult& result, int element, double integrity);
	/// @brief 記錄懸吊回饋不合法的輪位及輸入指標狀態。
	void log_suspension_feedback_error(int index, bool null_info);
	/// @brief 記錄配置回呼提供的路徑，沒有路徑時記錄空指標。
	void log_configure(const char* config_path);
	/// @brief 記錄可選的最終模擬時間，請求輸出警告彙總。
	void log_release(const std::optional<double>& simulation_time_s);

private:
	/// @brief 從最近的畫面輸出取得模擬時間；尚無輸出時回傳空值。
	std::optional<double> latest_simulation_time() const;
	/// @brief 依事件層級、可選模擬時間與訊息寫入事件日誌。
	void write(EventLevel level, const std::optional<double>& simulation_time_s, const char* message);

	EventLog& event_log_;
	const OutputStore& output_store_;
};
}
}
