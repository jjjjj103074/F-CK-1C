#pragma once

#include <filesystem>
#include <fstream>
#include <string>
#include <windows.h>

namespace TestFiles
{
/// @brief 提供隨物件生命週期清理的測試暫存目錄
class TemporaryDirectory final
{
public:
	/// @brief 以指定前綴建立唯一暫存目錄，失敗時保留空路徑。
	explicit TemporaryDirectory(const char* prefix = "efm")
	{
		// 取得唯一暫存路徑
		char temp_directory[MAX_PATH];
		char unique_path[MAX_PATH];
		if (GetTempPathA(MAX_PATH, temp_directory) == 0 ||
		    GetTempFileNameA(temp_directory, prefix, 0, unique_path) == 0)
		{
			return;
		}

		// 將占位檔案的路徑改為目錄
		DeleteFileA(unique_path);
		if (CreateDirectoryA(unique_path, nullptr) != 0)
		{
			path_ = unique_path;
		}
	}

	/// @brief 嘗試移除暫存目錄及其內容。
	~TemporaryDirectory()
	{
		std::error_code error;
		std::filesystem::remove_all(path_, error);
	}

	/// @brief 取得暫存目錄路徑，建立失敗時回傳空路徑
	const std::filesystem::path& path() const
	{
		return path_;
	}
	/// @brief 判斷暫存目錄是否成功建立
	bool valid() const
	{
		return !path_.empty();
	}

private:
	std::filesystem::path path_;
};

/// @brief 將文字以二進位模式寫入指定檔案
inline void write_text(const std::filesystem::path& path, const char* text)
{
	std::ofstream output(path, std::ios::binary);
	output << text;
}

/// @brief 以允許共享的方式讀取檔案內容，無法開啟或讀取時回傳空字串
inline std::string read_text_while_open(const std::filesystem::path& path)
{
	// 保留其他控制代碼的共享存取權
	const HANDLE file = CreateFileA(path.string().c_str(),
	                                GENERIC_READ,
	                                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
	                                nullptr,
	                                OPEN_EXISTING,
	                                FILE_ATTRIBUTE_NORMAL,
	                                nullptr);
	if (file == INVALID_HANDLE_VALUE)
	{
		return {};
	}

	// 取得檔案大小作為讀取上限
	LARGE_INTEGER size = {};
	if (!GetFileSizeEx(file, &size) || size.QuadPart < 0)
	{
		CloseHandle(file);
		return {};
	}

	// 讀取檔案並依實際讀取長度回傳
	std::string content(static_cast<std::size_t>(size.QuadPart), '\0');
	DWORD bytes_read = 0;
	const bool read =
	    content.empty() || ReadFile(file, content.data(), static_cast<DWORD>(content.size()), &bytes_read, nullptr);
	CloseHandle(file);
	content.resize(read ? bytes_read : 0);
	return content;
}
}
