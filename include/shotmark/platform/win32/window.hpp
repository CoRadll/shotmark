#pragma once

#include <windows.h>

namespace shotmark::platform::win32 {

// 注册主窗口类；失败返回 0。
ATOM registerWindowClass(HINSTANCE instance, WNDPROC wndProc);

// 创建普通的空窗口（初始隐藏），供 V1 热键唤起验收用。
HWND createMainWindow(HINSTANCE instance);

}  // namespace shotmark::platform::win32
