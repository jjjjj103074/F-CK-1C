#include "TestFileUtils.h"
#include "TestHarness.h"

#include "Common/Configuration/Configuration.h"

#include <filesystem>
#include <fstream>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
struct SampleConfiguration
{
	std::vector<double> values;
};

/// @brief 驗證根物件的 values 欄位並將陣列中的數值寫入測試設定。
void read_configuration(const Configuration::Value& root, SampleConfiguration& result)
{
	root.object({ "values" });
	const auto values = root.member("values");
	for (std::size_t index = 0; index < values.array_size(); ++index)
		result.values.push_back(values.element(index).number());
}

struct ProgramFailureConfiguration
{
};

/// @brief 拋出轉換邏輯錯誤以驗證載入器的例外傳遞。
void read_configuration(const Configuration::Value&, ProgramFailureConfiguration&)
{
	throw std::logic_error("conversion defect");
}

struct ResourceFailureConfiguration
{
};

/// @brief 拋出記憶體配置錯誤以驗證載入器的例外傳遞。
void read_configuration(const Configuration::Value&, ResourceFailureConfiguration&)
{
	throw std::bad_alloc();
}

/// @brief 收集設定載入診斷並管理共用回呼的生命週期。
class DiagnosticCapture final
{
public:
	/// @brief 以指定的 FM 根目錄初始化設定載入器並接收診斷。
	explicit DiagnosticCapture(const std::filesystem::path& root)
	{
		Configuration::initialize(root,
		                          [this](const Configuration::Diagnostic& diagnostic)
		                          {
			                          diagnostics.push_back(diagnostic);
		                          });
	}

	/// @brief 結束設定載入器並清除共用診斷回呼。
	~DiagnosticCapture()
	{
		Configuration::shutdown();
	}

	std::vector<Configuration::Diagnostic> diagnostics;
};
}

void run_configuration_loader_tests(Tests::Context& tests)
{
	// 建立測試設定檔所在的 FM 目錄
	TestFiles::TemporaryDirectory root("cfg");
	TEST_EXPECT(tests, root.valid());
	if (!root.valid())
		return;
	const auto fm = root.path() / "FM";
	std::filesystem::create_directory(fm);
	const auto file = fm / "LoaderTests.jsonc";
	DiagnosticCapture capture(fm);

	// 驗證讀檔工具接受空內容及大小上限內的檔案
	TestFiles::write_text(file, "");
	TEST_EXPECT(tests, Configuration::Tools::read_file(file).empty());
	constexpr std::size_t maximum_size = 16 * 1024 * 1024;
	std::filesystem::resize_file(file, maximum_size);
	TEST_EXPECT(tests, Configuration::Tools::read_file(file).size() == maximum_size);

	// 驗證讀檔工具拒絕超過大小上限的檔案
	std::filesystem::resize_file(file, maximum_size + 1);
	bool oversized_file = false;
	try
	{
		(void)Configuration::Tools::read_file(file);
	}
	catch (const Configuration::Error& error)
	{
		oversized_file = error.diagnostic().file.empty() && error.diagnostic().stage == "讀取" &&
		                 error.diagnostic().reason.find("16 MiB") != std::string::npos;
	}
	TEST_EXPECT(tests, oversized_file);

	// 核對超限診斷的來源與回報內容
	const auto oversized = Configuration::load<SampleConfiguration>("LoaderTests.jsonc");
	TEST_EXPECT(tests, !oversized.succeeded());
	TEST_EXPECT(tests, capture.diagnostics.size() == 1);
	if (!oversized.succeeded() && capture.diagnostics.size() == 1)
	{
		TEST_EXPECT(tests, oversized.error().file == std::filesystem::canonical(file));
		TEST_EXPECT(tests, oversized.error().stage == "讀取");
		TEST_EXPECT(tests, oversized.error().message().find("[Error] ") == 0);
		TEST_EXPECT(tests, capture.diagnostics[0].message() == oversized.error().message());
	}
	capture.diagnostics.clear();

	// 核對讀檔工具直接拋出的開啟錯誤
	const auto missing_file = fm / "Missing.jsonc";
	bool open_failure = false;
	try
	{
		(void)Configuration::Tools::read_file(missing_file);
	}
	catch (const Configuration::Error& error)
	{
		open_failure = error.diagnostic().file.empty() && error.diagnostic().stage == "讀取" &&
		               error.diagnostic().reason.find("開啟設定檔") != std::string::npos;
	}
	TEST_EXPECT(tests, open_failure);
	TEST_EXPECT(tests, capture.diagnostics.empty());

	// 核對載入器補齊來源的開啟診斷
	const auto unresolved = Configuration::load<SampleConfiguration>("Missing.jsonc");
	TEST_EXPECT(tests, !unresolved.succeeded());
	TEST_EXPECT(tests, capture.diagnostics.size() == 1);
	if (!unresolved.succeeded() && capture.diagnostics.size() == 1)
	{
		TEST_EXPECT(tests, unresolved.error().file == missing_file);
		TEST_EXPECT(tests, unresolved.error().stage == "讀取");
		TEST_EXPECT(tests, capture.diagnostics[0].message() == unresolved.error().message());
	}
	capture.diagnostics.clear();

	// 驗證含多位元組 UTF-8 註解的設定檔可載入
	TestFiles::write_text(file, "// UTF-8：é、繁體中文、\xf0\x9f\x98\x80\n{\"values\": [0, 1]}");
	const auto loaded = Configuration::load<SampleConfiguration>("LoaderTests.jsonc");
	TEST_EXPECT(tests, loaded.succeeded());
	if (loaded.succeeded())
		TEST_EXPECT(tests, loaded.value().values == std::vector<double>({ 0.0, 1.0 }));
	TEST_EXPECT(tests, capture.diagnostics.empty());

	// 驗證指回 FM 內的上層相對路徑可載入
	std::filesystem::create_directory(fm / "Nested");
	const auto parent_path = Configuration::load<SampleConfiguration>("Nested/../LoaderTests.jsonc");
	TEST_EXPECT(tests, parent_path.succeeded());
	if (parent_path.succeeded())
		TEST_EXPECT(tests, parent_path.value().values == std::vector<double>({ 0.0, 1.0 }));

	// 驗證副檔名不限制設定載入
	TestFiles::write_text(fm / "LoaderTests.txt", "{\"values\": [0, 1]}");
	const auto other_extension = Configuration::load<SampleConfiguration>("LoaderTests.txt");
	TEST_EXPECT(tests, other_extension.succeeded());
	if (other_extension.succeeded())
		TEST_EXPECT(tests, other_extension.value().values == std::vector<double>({ 0.0, 1.0 }));
	TEST_EXPECT(tests, capture.diagnostics.empty());

	// 拒絕指向 FM 內的絕對路徑
	bool path_failure = false;
	try
	{
		(void)Configuration::Tools::resolve_file(fm, std::filesystem::absolute(file));
	}
	catch (const Configuration::Error& error)
	{
		path_failure = error.diagnostic().file.empty() && error.diagnostic().stage == "讀取" &&
		               error.diagnostic().reason.find("絕對路徑") != std::string::npos;
	}
	TEST_EXPECT(tests, path_failure);
	TEST_EXPECT(tests, capture.diagnostics.empty());
	const auto absolute_path = Configuration::load<SampleConfiguration>(std::filesystem::absolute(file));
	TEST_EXPECT(tests, !absolute_path.succeeded());
	if (!absolute_path.succeeded())
		TEST_EXPECT(tests, absolute_path.error().reason.find("絕對路徑") != std::string::npos);

	// 拒絕指向 FM 外的相對路徑
	TestFiles::write_text(root.path() / "Outside.jsonc", "{\"values\": [0, 1]}");
	const auto outside_path = Configuration::load<SampleConfiguration>("../Outside.jsonc");
	TEST_EXPECT(tests, !outside_path.succeeded());
	if (!outside_path.succeeded())
		TEST_EXPECT(tests, outside_path.error().reason.find("不在 FM 內") != std::string::npos);
	TEST_EXPECT(tests, capture.diagnostics.size() == 2);
	capture.diagnostics.clear();

	// 核對不同無效值的完整欄位路徑診斷
	const char* invalid_field_sources[] = { "{\"values\": [\"\\u0031\"]}",
		                                    "{\"values\": [\"line\\nnext\"]}",
		                                    "{\"values\": [\"\\uD83D\\uDE00\"]}",
		                                    "{\"values\": [true]}",
		                                    "{\"values\": [null]}" };
	for (const auto* source : invalid_field_sources)
	{
		capture.diagnostics.clear();
		TestFiles::write_text(file, source);
		const auto result = Configuration::load<SampleConfiguration>("LoaderTests.jsonc");
		TEST_EXPECT(tests, !result.succeeded());
		if (!result.succeeded())
		{
			TEST_EXPECT(tests, result.error().field == "/values/0");
			TEST_EXPECT(tests, result.error().line == 0 && result.error().column == 0);
			TEST_EXPECT(tests, result.error().message().find("欄位=/values/0") != std::string::npos);
			TEST_EXPECT(tests, result.error().message().find("LoaderTests.jsonc 階段=") != std::string::npos);
		}
		TEST_EXPECT(tests, capture.diagnostics.size() == 1);
		if (!result.succeeded() && capture.diagnostics.size() == 1)
		{
			TEST_EXPECT(tests, result.error().file == std::filesystem::canonical(file));
			TEST_EXPECT(tests, capture.diagnostics[0].message() == result.error().message());
		}
	}

	// 驗證多餘欄位優先回報且只有一則診斷
	const char* extra_field_sources[] = { "{\"extra\": 1.0000, \"values\": [0]}", "{\"extra\": 1}" };
	for (const auto* source : extra_field_sources)
	{
		capture.diagnostics.clear();
		TestFiles::write_text(file, source);
		const auto result = Configuration::load<SampleConfiguration>("LoaderTests.jsonc");
		TEST_EXPECT(tests, !result.succeeded());
		TEST_EXPECT(tests, capture.diagnostics.size() == 1);
		if (!result.succeeded() && capture.diagnostics.size() == 1)
		{
			TEST_EXPECT(tests, result.error().field == "/extra");
			TEST_EXPECT(tests, result.error().reason == "多餘的欄位");
			TEST_EXPECT(tests, result.error().file == std::filesystem::canonical(file));
			TEST_EXPECT(tests, capture.diagnostics[0].message() == result.error().message());
		}
	}

	// 核對解析器原始的語法錯誤行列資訊
	capture.diagnostics.clear();
	TestFiles::write_text(file, "{\"values\": [0,\n]}");
	const auto syntax = Configuration::load<SampleConfiguration>("LoaderTests.jsonc");
	TEST_EXPECT(tests, !syntax.succeeded());
	if (!syntax.succeeded())
	{
		TEST_EXPECT(tests, syntax.error().stage == "解析");
		TEST_EXPECT(tests, syntax.error().line == 0 && syntax.error().column == 0);
		TEST_EXPECT(tests, syntax.error().reason.find("line 2, column 1") != std::string::npos);
	}
	TEST_EXPECT(tests, capture.diagnostics.size() == 1);
	if (!syntax.succeeded() && capture.diagnostics.size() == 1)
	{
		TEST_EXPECT(tests, syntax.error().file == std::filesystem::canonical(file));
		TEST_EXPECT(tests, capture.diagnostics[0].message() == syntax.error().message());
	}

	// 驗證原始 NUL 會回報解析錯誤
	capture.diagnostics.clear();
	const auto nul_source = std::string("{\"values\": [0]}") + '\0' + "{\"values\": [1]}";
	{
		std::ofstream output(file, std::ios::binary);
		output.write(nul_source.data(), static_cast<std::streamsize>(nul_source.size()));
	}
	const auto nul = Configuration::load<SampleConfiguration>("LoaderTests.jsonc");
	TEST_EXPECT(tests, !nul.succeeded());
	if (!nul.succeeded())
	{
		TEST_EXPECT(tests, nul.error().stage == "解析");
		TEST_EXPECT(tests, nul.error().reason.find("NUL（0x00）") != std::string::npos);
		TEST_EXPECT(tests, nul.error().reason.find("位元組 16") != std::string::npos);
	}
	TEST_EXPECT(tests, capture.diagnostics.size() == 1);

	// 驗證 Unicode 跳脫序列可解碼為 NUL
	auto escaped_nul_document = Configuration::Tools::parse_jsonc("\"\\u0000\"");
	TEST_EXPECT(tests, escaped_nul_document.root().string() == std::string(1, '\0'));

	// 核對解析工具直接拋出的錯誤內容
	capture.diagnostics.clear();
	bool parse_failure = false;
	try
	{
		(void)Configuration::Tools::parse_jsonc("{");
	}
	catch (const Configuration::Error& error)
	{
		parse_failure =
		    error.diagnostic().file.empty() && error.diagnostic().stage == "解析" && !error.diagnostic().reason.empty();
	}
	TEST_EXPECT(tests, parse_failure);

	// 核對欄位型別錯誤與完整欄位路徑
	bool field_failure = false;
	try
	{
		auto json_document = Configuration::Tools::parse_jsonc("{\"values\": [true]}");
		(void)json_document.root().member("values").element(0).number();
	}
	catch (const Configuration::Error& error)
	{
		field_failure = error.diagnostic().file.empty() && error.diagnostic().stage == "轉換與驗證" &&
		                error.diagnostic().field == "/values/0" &&
		                std::string(error.what()) == error.diagnostic().reason;
	}
	TEST_EXPECT(tests, field_failure);

	// 核對含斜線及波浪號的欄位路徑編碼
	bool extra_field_failure = false;
	try
	{
		auto json_document = Configuration::Tools::parse_jsonc("{\"nested\": {\"unknown/key~\": 1}}");
		json_document.root().member("nested").object({});
	}
	catch (const Configuration::Error& error)
	{
		extra_field_failure = error.diagnostic().file.empty() && error.diagnostic().field == "/nested/unknown~1key~0" &&
		                      error.diagnostic().reason == "多餘的欄位";
	}
	TEST_EXPECT(tests, extra_field_failure);
	TEST_EXPECT(tests, capture.diagnostics.empty());

	// 核對數值溢位的解析原因與來源檔案
	capture.diagnostics.clear();
	TestFiles::write_text(file, "{\"values\": [0, 1e400]}");
	const auto overflow = Configuration::load<SampleConfiguration>("LoaderTests.jsonc");
	TEST_EXPECT(tests, !overflow.succeeded());
	if (!overflow.succeeded())
	{
		TEST_EXPECT(tests, overflow.error().field.empty());
		TEST_EXPECT(tests, overflow.error().stage == "解析");
		TEST_EXPECT(tests, overflow.error().file.filename() == file.filename());
		TEST_EXPECT(tests, overflow.error().reason.find("overflow") != std::string::npos);
	}
	TEST_EXPECT(tests, capture.diagnostics.size() == 1);

	// 驗證有重複欄位名稱的設定仍可載入
	capture.diagnostics.clear();
	TestFiles::write_text(file, "{\"values\": [0], \"values\": [1]}");
	const auto duplicate = Configuration::load<SampleConfiguration>("LoaderTests.jsonc");
	TEST_EXPECT(tests, duplicate.succeeded());
	if (duplicate.succeeded())
		TEST_EXPECT(tests, duplicate.value().values.size() == 1);
	TEST_EXPECT(tests, capture.diagnostics.empty());

	// 核對必填欄位缺失的診斷
	capture.diagnostics.clear();
	TestFiles::write_text(file, "{}");
	const auto missing = Configuration::load<SampleConfiguration>("LoaderTests.jsonc");
	TEST_EXPECT(tests, !missing.succeeded());
	if (!missing.succeeded())
		TEST_EXPECT(tests, missing.error().field == "/values");
	TEST_EXPECT(tests, capture.diagnostics.size() == 1);
	if (!missing.succeeded() && capture.diagnostics.size() == 1)
	{
		TEST_EXPECT(tests, capture.diagnostics[0].file == std::filesystem::canonical(file));
		TEST_EXPECT(tests, capture.diagnostics[0].message() == missing.error().message());
	}

	// 驗證註解中的無效 UTF-8 不阻止載入
	const char* invalid_sequences[] = { "\xc0\xaf", "\xe0\x80\x80", "\xed\xa0\x80", "\xf4\x90\x80\x80", "\xe2\x82" };
	for (const auto* sequence : invalid_sequences)
	{
		capture.diagnostics.clear();
		const auto source = std::string("{\"values\": [0]} // ") + sequence;
		TestFiles::write_text(file, source.c_str());
		const auto result = Configuration::load<SampleConfiguration>("LoaderTests.jsonc");
		TEST_EXPECT(tests, result.succeeded());
		if (result.succeeded())
			TEST_EXPECT(tests, result.value().values == std::vector<double>({ 0.0 }));
		TEST_EXPECT(tests, capture.diagnostics.empty());

		// 驗證資料字串及欄位名稱中的無效編碼會被拒絕
		const std::string invalid_data_sources[] = { std::string("{\"values\": [\"") + sequence + "\"]}",
			                                         std::string("{\"values\": [0], \"") + sequence + "\": 1}" };
		for (const auto& invalid_source : invalid_data_sources)
		{
			capture.diagnostics.clear();
			TestFiles::write_text(file, invalid_source.c_str());
			const auto invalid_data = Configuration::load<SampleConfiguration>("LoaderTests.jsonc");
			TEST_EXPECT(tests, !invalid_data.succeeded());
			if (!invalid_data.succeeded())
			{
				TEST_EXPECT(tests, invalid_data.error().stage == "解析");
				TEST_EXPECT(tests, invalid_data.error().line == 0 && invalid_data.error().column == 0);
				TEST_EXPECT(tests, invalid_data.error().reason.find("parse error at line ") != std::string::npos);
				TEST_EXPECT(tests, invalid_data.error().reason.find("UTF-8") != std::string::npos);
			}
			TEST_EXPECT(tests, capture.diagnostics.size() == 1);
		}
	}

	// 驗證轉換邏輯錯誤直接向外傳遞
	capture.diagnostics.clear();
	TestFiles::write_text(file, "{\"values\": [0]}");
	bool program_failure = false;
	try
	{
		(void)Configuration::load<ProgramFailureConfiguration>("LoaderTests.jsonc");
	}
	catch (const std::logic_error& error)
	{
		program_failure = std::string(error.what()) == "conversion defect";
	}
	catch (const std::exception&)
	{
	}
	TEST_EXPECT(tests, program_failure);

	// 驗證資源例外向外傳遞且不記錄載入診斷
	bool resource_failure = false;
	try
	{
		(void)Configuration::load<ResourceFailureConfiguration>("LoaderTests.jsonc");
	}
	catch (const std::bad_alloc&)
	{
		resource_failure = true;
	}
	catch (const std::exception&)
	{
	}
	TEST_EXPECT(tests, resource_failure);
	TEST_EXPECT(tests, capture.diagnostics.empty());
}
