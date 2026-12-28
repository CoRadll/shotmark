#include "shotmark/platform/win32/autostart.hpp"

#include <windows.h>

#include <string>

namespace shotmark::platform::win32 {
namespace {

constexpr const wchar_t* kRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr const wchar_t* kValueName = L"Shotmark";

std::wstring currentExePath()
{
	std::wstring buffer(MAX_PATH, L'\0');
	for (;;) {
		DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
		if (length == 0) {
			return {};
		}
		if (length < static_cast<DWORD>(buffer.size())) {
			buffer.resize(length);
			return buffer;
		}
		buffer.resize(buffer.size() * 2);
	}
}

}  // namespace

void syncAutostart(bool enable)
{
	if (enable) {
		const std::wstring exe = currentExePath();
		if (exe.empty()) {
			return;
		}
		const std::wstring value = L"\"" + exe + L"\"";
		HKEY key = nullptr;
		if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) {
			return;
		}
		RegSetValueExW(key, kValueName, 0, REG_SZ,
			reinterpret_cast<const BYTE*>(value.c_str()),
			static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
		RegCloseKey(key);
	} else {
		HKEY key = nullptr;
		if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_SET_VALUE, &key) == ERROR_SUCCESS) {
			RegDeleteValueW(key, kValueName);
			RegCloseKey(key);
		}
	}
}

}  // namespace shotmark::platform::win32
