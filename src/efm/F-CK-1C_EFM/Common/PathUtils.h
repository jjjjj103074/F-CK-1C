#pragma once

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <share.h>
#include <string>

namespace Common
{
struct PathParts
{
	const char* base = nullptr;
	const char* relative = nullptr;
};

/// @brief 將指定路徑中的正斜線原地轉換成反斜線。
inline void normalize_path_separators(std::string& path)
{
	for (char& character : path)
	{
		if (character == '/')
		{
			character = '\\';
		}
	}
}

/// @brief 字元為正斜線或反斜線時回傳 true。
inline bool is_path_separator(char c)
{
	return c == '\\' || c == '/';
}

/// @brief 指定路徑可用二進位唯讀模式開啟時回傳 true。
inline bool path_file_exists(const std::string& path)
{
	FILE* f = _fsopen(path.c_str(), "rb", _SH_DENYNO);
	if (!f)
	{
		return false;
	}

	fclose(f);
	return true;
}

/// @brief 將路徑原地改成其目錄部分。空字串維持原值。
inline void path_dirname(std::string& path)
{
	if (path.empty())
	{
		return;
	}

	// 統一目錄分隔符號並移除非根目錄尾端分隔符
	normalize_path_separators(path);

	while (path.size() > 1 && is_path_separator(path.back()))
	{
		path.pop_back();
	}

	// 判定單層目錄及根目錄的邊界
	const std::size_t last_sep = path.find_last_of('\\');
	if (last_sep == std::string::npos)
	{
		path = ".";
		return;
	}

	if (last_sep == 0)
	{
		path.resize(1);
		return;
	}

	if (path.size() > 1 && path[1] == ':' && last_sep == 2)
	{
		path.resize(3);
		return;
	}

	// 截取父目錄
	path.resize(last_sep);
}

/// @brief 路徑的最後一個完整元件符合指定名稱時回傳 true，比對忽略大小寫。
inline bool path_has_component_suffix(const std::string& path, const char* component)
{
	if (!component)
	{
		return false;
	}

	// 確認路徑有足夠長度可比較尾端元件
	const size_t path_len = path.size();
	const size_t component_len = strlen(component);
	if (path_len < component_len)
	{
		return false;
	}

	// 比對尾端名稱與前方分隔邊界
	const char* suffix = path.c_str() + path_len - component_len;
	if (_stricmp(suffix, component) != 0)
	{
		return false;
	}

	return suffix == path.c_str() || is_path_separator(*(suffix - 1));
}

/// @brief 組合基礎目錄與相對部分，回傳統一分隔符號的路徑。
inline std::string build_path(const PathParts& parts)
{
	std::string path;
	// 加入有效基礎目錄與接合分隔符
	if (parts.base && parts.base[0] != '\0' && strcmp(parts.base, ".") != 0)
	{
		path = parts.base;
		if (!is_path_separator(path.back()))
		{
			path += '\\';
		}
	}

	// 接上相對路徑並統一分隔符
	if (parts.relative)
	{
		path += parts.relative;
	}
	normalize_path_separators(path);
	return path;
}

/// @brief 複製指定環境變數，回傳由 free 釋放的字串，無值或讀取失敗時回傳空指標。
inline std::unique_ptr<char, decltype(&std::free)> read_environment_variable(const char* name)
{
	char* value = nullptr;
	if (_dupenv_s(&value, nullptr, name) != 0)
	{
		return { nullptr, &std::free };
	}
	return { value, &std::free };
}

/// @brief 解析使用者目錄並寫出 DCS 日誌路徑，找不到可用的使用者目錄時回傳 false。
inline bool resolve_saved_games_logs_dir(std::string& out)
{
	// 讀取主要使用者目錄
	const auto userprofile = read_environment_variable("USERPROFILE");
	if (!userprofile || userprofile.get()[0] == '\0')
	{
		// 從磁碟代號與相對路徑組合使用者目錄
		const auto home_drive = read_environment_variable("HOMEDRIVE");
		const auto home_path = read_environment_variable("HOMEPATH");
		if (home_drive && home_drive.get()[0] != '\0' && home_path && home_path.get()[0] != '\0')
		{
			const std::string home = std::string(home_drive.get()) + home_path.get();
			out = build_path({ home.c_str(), "Saved Games\\DCS\\Logs" });
			return true;
		}

		return false;
	}

	// 組合 DCS 日誌目錄
	out = build_path({ userprofile.get(), "Saved Games\\DCS\\Logs" });
	return true;
}
}
