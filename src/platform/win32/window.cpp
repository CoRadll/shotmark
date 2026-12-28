#include "shotmark/platform/win32/window.hpp"

namespace shotmark::platform::win32 {
namespace {

constexpr const wchar_t* kClassName = L"ShotmarkWindow";
constexpr const wchar_t* kWindowTitle = L"Shotmark";

}  // namespace

ATOM registerWindowClass(HINSTANCE instance, WNDPROC wndProc)
{
	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(wc);
	wc.style = CS_HREDRAW | CS_VREDRAW;
	wc.lpfnWndProc = wndProc;
	wc.hInstance = instance;
	wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
	wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
	wc.hbrBackground = nullptr;  // 覆盖层由 Direct2D 绘制，不要系统擦背景
	wc.lpszClassName = kClassName;
	return RegisterClassExW(&wc);
}

HWND createMainWindow(HINSTANCE instance)
{
	// 无边框全屏覆盖层（主屏物理像素，DPI 感知后 GetSystemMetrics 即物理尺寸）；
	// 置顶、不进任务栏/Alt+Tab；不带 WS_VISIBLE：初始隐藏，等热键触发再显示。
	const int width = GetSystemMetrics(SM_CXSCREEN);
	const int height = GetSystemMetrics(SM_CYSCREEN);
	return CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, kClassName, kWindowTitle, WS_POPUP,
		0, 0, width, height, nullptr, nullptr, instance, nullptr);
}

}  // namespace shotmark::platform::win32
