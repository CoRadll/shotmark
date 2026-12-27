#pragma once

#include <string>

namespace shotmark::platform::win32 {

// 配置项及缺省值；之后由 config.ini 的 [shotmark] 段提供。
struct Config {
	std::string hotkey = "Ctrl+Alt+G";
	bool autostart = true;
};

// V1 阶段临时实现：无条件返回默认配置（不读文件）。之后替换为读取
// %LOCALAPPDATA%\Shotmark\config.ini，接口不变。
Config loadConfig();

}  // namespace shotmark::platform::win32
