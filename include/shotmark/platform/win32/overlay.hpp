#pragma once

#include <windows.h>

#include "shotmark/platform/win32/screenCapture.hpp"

struct ID2D1Factory;
struct ID2D1HwndRenderTarget;
struct ID2D1Bitmap;

namespace shotmark::platform::win32 {

// V2 覆盖层渲染：冻结的整屏画面 + 整体半透明黑遮罩（U2）。
// 只负责画；窗口显示/隐藏、ESC 等由 app 的消息处理负责。
class Overlay {
public:
	Overlay() = default;
	~Overlay();
	Overlay(const Overlay&) = delete;
	Overlay& operator=(const Overlay&) = delete;

	// 热键触发时调用：抓主屏并准备 Direct2D 位图；成功返回 true。
	bool capture(HWND hwnd);
	// WM_PAINT 时调用：画冻结画面，再盖一层半透明黑遮罩。
	void paint();
	// 隐藏时调用：释放这次抓屏的像素和位图。
	void clear();

private:
	bool ensureRenderTarget();
	bool createBitmapFromCapture();
	void releaseBitmap();
	void releaseRenderTarget();

	HWND hwnd_ = nullptr;
	ID2D1Factory* factory_ = nullptr;
	ID2D1HwndRenderTarget* renderTarget_ = nullptr;
	ID2D1Bitmap* bitmap_ = nullptr;
	ScreenCapture capture_;
};

}  // namespace shotmark::platform::win32
