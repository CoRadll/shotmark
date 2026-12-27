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
	wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH));
	wc.lpszClassName = kClassName;
	return RegisterClassExW(&wc);
}

HWND createMainWindow(HINSTANCE instance)
{
	// 不带 WS_VISIBLE：初始隐藏，等热键触发再显示。
	return CreateWindowExW(0, kClassName, kWindowTitle, WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT, CW_USEDEFAULT, 480, 320, nullptr, nullptr, instance, nullptr);
}

}  // namespace shotmark::platform::win32
