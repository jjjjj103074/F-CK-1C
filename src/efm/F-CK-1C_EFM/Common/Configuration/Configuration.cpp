#include "Configuration.h"

#include <utility>

namespace
{
std::filesystem::path fm_root; // 共用的 FM 根目錄。
Configuration::DiagnosticReporter report_diagnostic; // 設定載入失敗的診斷出口。
}

namespace Configuration
{
std::optional<Diagnostic> detail::load(const std::filesystem::path& relative_path,
                                       const std::function<void(const Value&)>& convert)
{
	// 設定檔路徑
	auto file_path = fm_root / relative_path;
	try
	{
		// 解析與驗證檔案位置
		file_path = Tools::resolve_file(fm_root, relative_path);

		// 讀取設定檔原文
		auto source_text = Tools::read_file(file_path);

		// 將設定檔轉成 JSON 資料樹
		auto json_document = Tools::parse_jsonc(std::move(source_text));

		// 轉換成指定的設定結構
		convert(json_document.root());

		return std::nullopt;
	}
	catch (const Error& error)
	{
		// 補上診斷的來源檔案
		Diagnostic diagnostic = error.diagnostic();
		diagnostic.file = file_path;

		// 回報設定載入失敗
		if (report_diagnostic)
			report_diagnostic(diagnostic);
		return diagnostic;
	}
}

void initialize(std::filesystem::path root, DiagnosticReporter reporter)
{
	// 驗證診斷回報函式
	if (!reporter)
		throw std::invalid_argument("Configuration 必須提供診斷回報出口");

	// 設定 FM 根目錄與回報函式
	const auto absolute_root = root.empty() ? root : std::filesystem::absolute(root);
	fm_root = absolute_root;
	report_diagnostic = std::move(reporter);
}

void shutdown() noexcept
{
	report_diagnostic = nullptr;
	fm_root.clear();
}

}
