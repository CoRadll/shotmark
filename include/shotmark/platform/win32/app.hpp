#pragma once

#include <windows.h>

namespace shotmark::platform::win32 {

// 程序入口：DPI 感知、单实例、创建窗口、注册热键、跑消息循环。
int runApp(HINSTANCE instance);

}  // namespace shotmark::platform::win32
