#pragma once

#include <windows.h>

#include "shotmark/core/selection.hpp"
#include "shotmark/platform/win32/screenCapture.hpp"

struct ID2D1Factory;
struct ID2D1HwndRenderTarget;
struct ID2D1Bitmap;
struct IDWriteFactory;
struct IDWriteTextFormat;

namespace shotmark::platform::win32 {

// 覆盖层：冻结的整屏画面 + 整体变暗遮罩 + V3 选区交互与绘制。
// 鼠标消息由 app 转发进来；窗口显示/隐藏仍由 app 的消息处理负责。
class Overlay {
public:
	Overlay() = default;
	~Overlay();
	Overlay(const Overlay&) = delete;
	Overlay& operator=(const Overlay&) = delete;

	// 热键触发时调用：抓主屏并准备 Direct2D 位图；成功返回 true。
	bool capture(HWND hwnd);
	// WM_PAINT 时调用：画冻结画面、遮罩、选区、手柄与尺寸提示。
	void paint();
	// 隐藏时调用：释放这次抓屏的像素和位图，并清空交互状态。
	void clear();

	// V3 交互事件；坐标为客户区物理像素。
	void onMouseDown(core::Point p);
	void onMouseMove(core::Point p);
	void onMouseUp(core::Point p);
	// 给定鼠标位置当前应显示的光标（WM_SETCURSOR / WM_MOUSEMOVE 时调用）。
	HCURSOR cursorAt(core::Point p) const;

	// 当前是否有有效选区；selection() 供后续 V4 输出使用。
	bool hasSelection() const noexcept { return hasSelection_; }
	const core::Rect& selection() const noexcept { return selection_; }

private:
	enum class DragMode { None, Selecting, Moving, Resizing };

	bool ensureRenderTarget();
	bool ensureTextResources();
	bool createBitmapFromCapture();
	void releaseBitmap();
	void releaseRenderTarget();
	void resetInteraction();
	void updateSelection(core::Point p);

	HWND hwnd_ = nullptr;
	ID2D1Factory* factory_ = nullptr;
	ID2D1HwndRenderTarget* renderTarget_ = nullptr;
	ID2D1Bitmap* bitmap_ = nullptr;
	IDWriteFactory* writeFactory_ = nullptr;
	IDWriteTextFormat* textFormat_ = nullptr;
	ScreenCapture capture_;

	// V3 交互状态：None + 无选区 = 空状态；None + 有选区 = 已选区等操作。
	DragMode mode_ = DragMode::None;
	bool hasSelection_ = false;
	core::Rect selection_{};
	core::Point dragStart_{};   // 按下时的鼠标点
	core::Rect dragOrigin_{};   // 按下时的选区（移动/调整用）
	core::HitTarget handle_ = core::HitTarget::None;
};

}  // namespace shotmark::platform::win32
