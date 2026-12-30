#include "shotmark/platform/win32/app.hpp"

#include <windows.h>
#include <windowsx.h>
#include <objbase.h>

#include <cctype>
#include <optional>
#include <string>

#include "shotmark/core/hotkey.hpp"
#include "shotmark/platform/win32/autostart.hpp"
#include "shotmark/platform/win32/clipboard.hpp"
#include "shotmark/platform/win32/config.hpp"
#include "shotmark/platform/win32/overlay.hpp"
#include "shotmark/platform/win32/pngEncoder.hpp"
#include "shotmark/platform/win32/saveDialog.hpp"
#include "shotmark/platform/win32/singleInstance.hpp"
#include "shotmark/platform/win32/window.hpp"

namespace shotmark::platform::win32 {
namespace {

constexpr UINT kHotkeyId = 1;
constexpr UINT_PTR kConfigTimerId = 1;
constexpr UINT kConfigPollIntervalMs = 1000;

HWND g_hwnd = nullptr;
Overlay g_overlay;
std::optional<core::Hotkey> g_currentHotkey;  // 当前已采纳的热键（解析后的值）
bool g_autostart = true;

// 鼠标消息 lParam 里的客户区坐标（有符号：鼠标带捕获拖出屏幕时可能越界）。
core::Point mousePointFromLParam(LPARAM lParam)
{
	return core::Point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
}

// 按鼠标当前位置更新覆盖层光标（边/角/内部/空白各不相同）。
void updateOverlayCursor(HWND hwnd)
{
	POINT pt{};
	if (!GetCursorPos(&pt)) {
		return;
	}
	ScreenToClient(hwnd, &pt);
	SetCursor(g_overlay.cursorAt(core::Point{pt.x, pt.y}));
}

// 退出本次截图交互：释放鼠标捕获、清掉抓屏与选区状态、隐藏覆盖层回后台。
void cancelOverlay(HWND hwnd)
{
	if (GetCapture() == hwnd) {
		ReleaseCapture();
	}
	g_overlay.clear();
	ShowWindow(hwnd, SW_HIDE);
}

void showError(HWND hwnd, const std::wstring& message)
{
	MessageBoxW(hwnd, message.c_str(), L"Shotmark", MB_OK | MB_ICONERROR);
}

// 复制：裁出选区像素 → 写剪贴板 → 成功即退出覆盖层；失败 MessageBox，覆盖层保持原状（R9）。
void performCopy(HWND hwnd)
{
	const core::CroppedImage image = g_overlay.cropSelection();
	if (image.pixels.empty()) {
		showError(hwnd, L"复制失败：没有可用的选区图像。");
		return;
	}
	std::wstring error;
	if (!writeImageToClipboard(hwnd, image, error)) {
		showError(hwnd, error.empty() ? L"复制失败：无法写入剪贴板。" : error);
		return;
	}
	cancelOverlay(hwnd);
}

// 保存：裁出选区像素 → 先清空并隐藏覆盖层退出截图（R7）→ 弹系统保存对话框 → WIC 写 PNG。
// 用户取消、保存失败都留在后台；失败用 MessageBox 提示（R9）。
void performSave(HWND hwnd)
{
	const core::CroppedImage image = g_overlay.cropSelection();
	if (image.pixels.empty()) {
		showError(hwnd, L"保存失败：没有可用的选区图像。");
		return;
	}
	cancelOverlay(hwnd);

	std::wstring path;
	std::wstring error;
	bool canceled = false;
	if (!choosePngSavePath(hwnd, path, canceled, error)) {
		if (!canceled) {
			showError(hwnd, error.empty() ? L"保存失败：无法打开保存对话框。" : error);
		}
		return;
	}
	if (!savePng(path, image, error)) {
		showError(hwnd, error.empty() ? L"保存失败：无法写入文件。" : error);
	}
}

// Direct2D 需要 COM 初始化；进入 runApp 时初始化，离开时自动反初始化。
struct ComGuard {
	ComGuard()
	{
		initialized_ = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
	}
	~ComGuard()
	{
		if (initialized_) {
			CoUninitialize();
		}
	}
	bool initialized_ = false;
};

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

// 覆盖式切换（D1）：先注销旧热键，再尝试注册新热键；无论成败都记下新值，静默处理。
void applyHotkey(const core::Hotkey& hotkey)
{
	UnregisterHotKey(g_hwnd, kHotkeyId);
	RegisterHotKey(g_hwnd, kHotkeyId, toWinModifiers(hotkey.modifiers), hotkey.vk);
	g_currentHotkey = hotkey;
}

// 解析配置里的热键字符串；非法值回退默认热键，并把文件里的非法值写回默认。
core::Hotkey resolveHotkey(const std::string& text)
{
	std::optional<core::Hotkey> parsed = core::parseHotkey(text);
	if (!parsed.has_value()) {
		writeHotkey(kDefaultHotkey);
		parsed = core::parseHotkey(kDefaultHotkey);
	}
	return *parsed;
}

// autostart 只有（不区分大小写的）false 表示关闭，其余一律 true；
// 非规范写法（如 TRUE / yes / 拼错）写回规范文本 true/false。
bool resolveAutostart(const std::string& raw)
{
	std::string lower = raw;
	for (char& c : lower) {
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	}
	const bool enabled = (lower != "false");
	const char* canonical = enabled ? "true" : "false";
	if (raw != canonical) {
		writeAutostart(canonical);
	}
	return enabled;
}

// 每秒轮询：读配置 → 热键（非法回退默认、变化才覆盖式切换）→ autostart 变化才同步 Run 键。
void refreshConfig()
{
	const Config config = loadConfig();

	const core::Hotkey hotkey = resolveHotkey(config.hotkey);
	if (!g_currentHotkey.has_value() || !(*g_currentHotkey == hotkey)) {
		applyHotkey(hotkey);
	}

	const bool autostart = resolveAutostart(config.autostart);
	if (autostart != g_autostart) {
		syncAutostart(autostart);
		g_autostart = autostart;
	}
}

LRESULT CALLBACK wndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message) {
	case WM_HOTKEY:
		// V2：热键 → 抓屏冻结 → 显示覆盖层（整体变暗）；已显示时再按热键不做额外处理。
		if (wParam == kHotkeyId && !IsWindowVisible(hwnd)) {
			if (g_overlay.capture(hwnd)) {
				ShowWindow(hwnd, SW_SHOW);
				// 全屏游戏激活期间系统可能把已有的 topmost 窗口降级；显示时重新置顶并抬到最上层。
				SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
				BringWindowToTop(hwnd);
				SetForegroundWindow(hwnd);
				SetFocus(hwnd);
				InvalidateRect(hwnd, nullptr, FALSE);
				UpdateWindow(hwnd);
			}
		}
		return 0;
	case WM_TIMER:
		if (wParam == kConfigTimerId) {
			refreshConfig();
			return 0;
		}
		return DefWindowProcW(hwnd, message, wParam, lParam);
	case WM_ERASEBKGND:
		return 1;  // 覆盖层内容由 Direct2D 绘制，不让系统擦背景
	case WM_CTLCOLOREDIT: {
		LRESULT result = 0;
		if (g_overlay.handleCtlColorEdit(wParam, lParam, result)) {
			return result;
		}
		return DefWindowProcW(hwnd, message, wParam, lParam);
	}
	case WM_PAINT:
	{
		PAINTSTRUCT ps{};
		BeginPaint(hwnd, &ps);
		g_overlay.paint();
		EndPaint(hwnd, &ps);
		return 0;
	}
	case WM_LBUTTONDOWN:
		if (IsWindowVisible(hwnd)) {
			const ToolbarAction action = g_overlay.onMouseDown(mousePointFromLParam(lParam));
			if (action == ToolbarAction::Copy) {
				performCopy(hwnd);
			} else if (action == ToolbarAction::Save) {
				performSave(hwnd);
			} else if (action == ToolbarAction::Close) {
				cancelOverlay(hwnd);
			} else if (g_overlay.isInteracting()) {
				SetCapture(hwnd);
			}
			// 工具切换、调色板、撤销、清空等都会改覆盖层状态，统一重绘。
			if (IsWindowVisible(hwnd)) {
				InvalidateRect(hwnd, nullptr, FALSE);
			}
		}
		return 0;
	case WM_MOUSEMOVE:
		if (IsWindowVisible(hwnd)) {
			if (g_overlay.onMouseMove(mousePointFromLParam(lParam))) {
				InvalidateRect(hwnd, nullptr, FALSE);
			}
			updateOverlayCursor(hwnd);
		}
		return 0;
	case WM_LBUTTONUP:
		if (GetCapture() == hwnd) {
			g_overlay.onMouseUp(mousePointFromLParam(lParam));
			ReleaseCapture();
			InvalidateRect(hwnd, nullptr, FALSE);
		}
		return 0;
	case WM_RBUTTONDOWN:
		if (IsWindowVisible(hwnd)) {
			cancelOverlay(hwnd);
		}
		return 0;
	case WM_SETCURSOR:
		if (LOWORD(lParam) == HTCLIENT) {
			updateOverlayCursor(hwnd);
			return TRUE;
		}
		return DefWindowProcW(hwnd, message, wParam, lParam);
	case WM_KEYDOWN:
		if (wParam == VK_ESCAPE) {
			if (IsWindowVisible(hwnd) && g_overlay.cancelActiveTool()) {
				InvalidateRect(hwnd, nullptr, FALSE);
				return 0;
			}
			cancelOverlay(hwnd);
			return 0;
		}
		if (wParam == 'Z' && (GetKeyState(VK_CONTROL) & 0x8000) != 0) {
			if (IsWindowVisible(hwnd) && g_overlay.undoAnnotation()) {
				InvalidateRect(hwnd, nullptr, FALSE);
			}
			return 0;
		}
		return DefWindowProcW(hwnd, message, wParam, lParam);
	case WM_CLOSE:
		// 无边框覆盖层没有关闭按钮；Alt+F4 等仍走这里：释放这次抓屏并隐藏回后台。
		cancelOverlay(hwnd);
		return 0;
	case WM_DESTROY:
		g_overlay.clear();
		UnregisterHotKey(hwnd, kHotkeyId);
		KillTimer(hwnd, kConfigTimerId);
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

	// Direct2D 需要 COM（MTA/STA 均可；单线程 GUI 用 STA）。
	ComGuard comGuard;

	if (registerWindowClass(instance, wndProc) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
		return 1;
	}
	g_hwnd = createMainWindow(instance);
	if (g_hwnd == nullptr) {
		return 1;
	}

	// 启动：读配置 → 热键解析（非法回退默认并写回）→ 注册 → autostart 解释并同步 Run 键。
	const Config config = loadConfig();
	applyHotkey(resolveHotkey(config.hotkey));
	g_autostart = resolveAutostart(config.autostart);
	syncAutostart(g_autostart);

	SetTimer(g_hwnd, kConfigTimerId, kConfigPollIntervalMs, nullptr);

	MSG msg{};
	while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}
	return static_cast<int>(msg.wParam);
}

}  // namespace shotmark::platform::win32
