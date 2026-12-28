#include "shotmark/platform/win32/config.hpp"

#include <windows.h>
#include <shlobj.h>
#include <objbase.h>
#include <cstring>
namespace shotmark::platform::win32
{
	Config loadConfig()
	{
		std::string hotkey = "";
		std::string autostart = "";

		PWSTR raw = nullptr;
		if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &raw)))
			return Config{};

		std::wstring dir = raw;
		CoTaskMemFree(raw);
		dir = dir + L"\\Shotmark";
		const std::wstring path = dir + L"\\config.ini";

		if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
		{
			CreateDirectoryW(dir.c_str(), nullptr);
			const std::wstring wideDefaultHotkey(kDefaultHotkey, kDefaultHotkey + std::strlen(kDefaultHotkey));
			WritePrivateProfileStringW(L"shotmark", L"hotkey", wideDefaultHotkey.c_str(), path.c_str());
			const std::wstring wideDefaultAutostart(kDefaultAutostart, kDefaultAutostart + std::strlen(kDefaultAutostart));
			WritePrivateProfileStringW(L"shotmark", L"autostart", wideDefaultAutostart.c_str(), path.c_str());
		}
		wchar_t buf[256] = {};
		UINT n = GetPrivateProfileStringW(L"shotmark", L"hotkey", L"", buf, 256, path.c_str());
		if(n == 0)
			hotkey = kDefaultHotkey;
		else
		{
			int bytes = WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(n), nullptr, 0, nullptr, nullptr);
			std::string value(static_cast<size_t>(bytes), '\0');
			WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(n), value.data(), bytes, nullptr, nullptr);
			hotkey = value;
		}

		n = GetPrivateProfileStringW(L"shotmark", L"autostart", L"", buf, 256, path.c_str());
		if(n == 0)
			autostart = kDefaultAutostart;
		else
		{
			int bytes = WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(n), nullptr, 0, nullptr, nullptr);
			std::string value(static_cast<size_t>(bytes), '\0');
			WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(n), value.data(), bytes, nullptr, nullptr);
			autostart = value;
		}
		return Config{hotkey, autostart};
	}

	// 把值写回 [shotmark] 段对应键；只写不校验。
	namespace
	{
		void writeValue(const wchar_t* key, std::string_view value)
		{
			PWSTR raw = nullptr;
			if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &raw)))
				return;
			std::wstring dir = raw;
			CoTaskMemFree(raw);
			dir = dir + L"\\Shotmark";
			const std::wstring path = dir + L"\\config.ini";

			const int length = MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
			if (length <= 0)
				return;
			std::wstring wide(static_cast<size_t>(length), L'\0');
			MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), wide.data(), length);
			WritePrivateProfileStringW(L"shotmark", key, wide.c_str(), path.c_str());
		}
	}

	void writeHotkey(std::string_view hotkey)
	{
		writeValue(L"hotkey", hotkey);
	}

	void writeAutostart(std::string_view value)
	{
		writeValue(L"autostart", value);
	}
}  // namespace shotmark::platform::win32
