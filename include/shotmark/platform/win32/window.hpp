#pragma once

#include <windows.h>

namespace shotmark::platform::win32 {

// 注册主窗口类；失败返回 0。
ATOM registerWindowClass(HINSTANCE instance, WNDPROC wndProc);

// 创建无边框全屏置顶的覆盖层窗口（主屏、初始隐藏）；V2 起由 Direct2D 绘制。
HWND createMainWindow(HINSTANCE instance);

}  // namespace shotmark::platform::win32
