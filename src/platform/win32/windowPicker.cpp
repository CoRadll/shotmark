#include "shotmark/platform/win32/windowPicker.hpp"

#include <dwmapi.h>

#include <cwchar>

namespace shotmark::platform::win32 {
namespace {

// 桌面（Progman / WorkerW）与任务栏（Shell_TrayWnd / Shell_SecondaryTrayWnd）按类名识别。
// 这些是壳窗口：点它们等于点桌面空白，不应该被选成窗口。
bool isShellWindow(HWND hwnd)
{
	wchar_t className[64]{};
	if (GetClassNameW(hwnd, className, static_cast<int>(sizeof(className) / sizeof(className[0]))) <= 0) {
		return false;
	}
	return wcscmp(className, L"Progman") == 0 || wcscmp(className, L"WorkerW") == 0 ||
		wcscmp(className, L"Shell_TrayWnd") == 0 ||
		wcscmp(className, L"Shell_SecondaryTrayWnd") == 0;
}

// 窗口级过滤：与光标位置无关的那些条件。
bool isCandidate(HWND hwnd, DWORD ownProcessId)
{
	if (hwnd == nullptr || !IsWindowVisible(hwnd) || IsIconic(hwnd)) {
		return false;
	}
	DWORD processId = 0;
	GetWindowThreadProcessId(hwnd, &processId);
	if (processId == ownProcessId) {
		return false;  // 包括本覆盖层自己
	}
	if ((GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) != 0) {
		return false;
	}
	DWORD cloaked = 0;
	if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) &&
		cloaked != 0) {
		return false;  // UWP 后台帧等：DWM 说它不在屏幕上，就不用
	}
	return !isShellWindow(hwnd);
}

// 取窗口的视觉边界：优先 DWM 扩展帧边界（不含不可见的调整边框/阴影，与肉眼看到的一致）；
// 拿不到时退回 GetWindowRect。要求是正尺寸矩形。
bool windowBounds(HWND hwnd, RECT& bounds)
{
	if (SUCCEEDED(DwmGetWindowAttribute(
			hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &bounds, sizeof(bounds))) &&
		bounds.right > bounds.left && bounds.bottom > bounds.top) {
		return true;
	}
	return GetWindowRect(hwnd, &bounds) != 0 && bounds.right > bounds.left &&
		bounds.bottom > bounds.top;
}

struct EnumContext {
	DWORD ownProcessId = 0;
	core::Point point{};
	bool found = false;
	RECT rect{};
};

// EnumWindows 按 Z 序从上往下回调；第一个满足「候选 + 边界包含该点」的窗口就是结果。
BOOL CALLBACK enumProc(HWND hwnd, LPARAM lParam)
{
	auto* context = reinterpret_cast<EnumContext*>(lParam);
	if (!isCandidate(hwnd, context->ownProcessId)) {
		return TRUE;
	}
	RECT bounds{};
	if (!windowBounds(hwnd, bounds)) {
		return TRUE;
	}
	if (context->point.x < bounds.left || context->point.x >= bounds.right ||
		context->point.y < bounds.top || context->point.y >= bounds.bottom) {
		return TRUE;
	}
	context->rect = bounds;
	context->found = true;
	return FALSE;  // 找到最上面的就停
}

}  // namespace

std::optional<core::Rect> windowRectAt(core::Point screenPoint)
{
	EnumContext context;
	context.ownProcessId = GetCurrentProcessId();
	context.point = screenPoint;
	EnumWindows(enumProc, reinterpret_cast<LPARAM>(&context));
	if (!context.found) {
		return std::nullopt;
	}
	return core::Rect{context.rect.left, context.rect.top, context.rect.right, context.rect.bottom};
}

}  // namespace shotmark::platform::win32
