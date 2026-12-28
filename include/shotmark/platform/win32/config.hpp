#pragma once

#include <string>
#include <string_view>

namespace shotmark::platform::win32 {

inline constexpr const char* kDefaultHotkey = "Ctrl+Alt+G";
inline constexpr const char* kDefaultAutostart = "true";

// 配置项：从 config.ini 的 [shotmark] 段读出的原始字符串（缺项/空值时填默认字符串）。
// 合法性与回退（热键解析、autostart 的 bool 解释与写回）由 app 层判断。
struct Config {
	std::string hotkey = kDefaultHotkey;
	std::string autostart = kDefaultAutostart;
};

// 读取 %LOCALAPPDATA%\Shotmark\config.ini；文件不存在时先生成一份默认配置。
Config loadConfig();

// 只把值写回 [shotmark] 段的对应键，不判断合法性。
void writeHotkey(std::string_view hotkey);
void writeAutostart(std::string_view value);

}  // namespace shotmark::platform::win32
