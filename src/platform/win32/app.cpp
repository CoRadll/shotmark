#include "shotmark/platform/win32/app.hpp"

#include <windows.h>

#include <optional>

#include "shotmark/core/hotkey.hpp"
#include "shotmark/platform/win32/config.hpp"
#include "shotmark/platform/win32/singleInstance.hpp"
#include "shotmark/platform/win32/window.hpp"

namespace shotmark::platform::win32 {
namespace {

constexpr UINT kHotkeyId = 1;

HWND g_hwnd = nullptr;
bool g_hotkeyRegistered = false;

// core 的修饰键位标志 → Win32 MOD_* 常量。
UINT toWinModifiers(unsigned modifiers)
{
	UINT result = 0;
	if (modifiers & core::kModCtrl) {
		result |= MOD_CONTROL;
	}
	if (modifiers & core::kModShift) {
		result |= MOD_SHIFT;
	}
	if (modifiers & core::kModAlt) {
		result |= MOD_ALT;
	}
	if (modifiers & core::kModWin) {
		result |= MOD_WIN;
	}
	return result;
}

LRESULT CALLBACK wndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message) {
	case WM_HOTKEY:
		if (wParam == kHotkeyId) {
			ShowWindow(hwnd, SW_SHOW);
			SetForegroundWindow(hwnd);
		}
		return 0;
	case WM_CLOSE:
		// V1 空窗口：点 X / Alt+F4 只隐藏，不销毁，进程继续在后台等热键。
		ShowWindow(hwnd, SW_HIDE);
		return 0;
	case WM_DESTROY:
		if (g_hotkeyRegistered) {
			UnregisterHotKey(hwnd, kHotkeyId);
			g_hotkeyRegistered = false;
		}
		PostQuitMessage(0);
		return 0;
	default:
		return DefWindowProcW(hwnd, message, wParam, lParam);
	}
}

}  // namespace

int runApp(HINSTANCE instance)
{
	// U6：启动时声明 Per-Monitor V2 DPI 感知。
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

	// R6：单实例；已有实例直接退出。
	SingleInstance singleInstance;
	if (!singleInstance.acquired()) {
		return 0;
	}

	if (registerWindowClass(instance, wndProc) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
		return 1;
	}
	g_hwnd = createMainWindow(instance);
	if (g_hwnd == nullptr) {
		return 1;
	}

	// 配置（当前是写死默认值的临时实现）→ 热键解析 → 注册。
	// 注册失败静默处理（D1），程序继续跑，用户自己会发现热键没反应。
	const Config config = loadConfig();
	std::optional<core::Hotkey> hotkey = core::parseHotkey(config.hotkey);
	if (!hotkey.has_value()) {
		hotkey = core::parseHotkey("Ctrl+Alt+G");
	}
	if (!hotkey.has_value()) {
		return 1;
	}
	g_hotkeyRegistered = RegisterHotKey(g_hwnd, kHotkeyId, toWinModifiers(hotkey->modifiers), hotkey->vk) != FALSE;

	MSG msg{};
	while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}
	return static_cast<int>(msg.wParam);
}

}  // namespace shotmark::platform::win32
