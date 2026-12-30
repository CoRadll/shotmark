#pragma once

#include <windows.h>

#include "shotmark/core/annotation.hpp"
#include "shotmark/core/imageCrop.hpp"
#include "shotmark/core/selection.hpp"
#include "shotmark/platform/win32/screenCapture.hpp"

struct ID2D1Factory;
struct ID2D1HwndRenderTarget;
struct ID2D1Bitmap;
struct IDWriteFactory;
struct IDWriteTextFormat;

namespace shotmark::platform::win32 {

// 工具条按钮对应的动作（V4）。None 表示没有点中按钮。
enum class ToolbarAction { None, Copy, Save };

// 覆盖层：冻结的整屏画面 + 整体变暗遮罩 + V3 选区交互与绘制。
// V4 增加选区旁的图标工具条（复制/保存 + 标注预留区）。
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

	// 交互事件；坐标为客户区物理像素。
	// onMouseDown：无选区/选区处按下开始交互；点中工具条按钮时返回对应动作且不改变选区。
	ToolbarAction onMouseDown(core::Point p);
	// onMouseMove：拖拽中更新选区；空闲时更新工具条悬停态。返回 true 表示需要重绘。
	bool onMouseMove(core::Point p);
	void onMouseUp(core::Point p);
	// 给定鼠标位置当前应显示的光标（WM_SETCURSOR / WM_MOUSEMOVE 时调用）。
	HCURSOR cursorAt(core::Point p) const;

	// 当前是否有有效选区；selection() 供后续 V4 输出使用。
	bool hasSelection() const noexcept { return hasSelection_; }
	const core::Rect& selection() const noexcept { return selection_; }
	// 是否有正在进行的拖拽（新建/移动/调整）。
	bool isInteracting() const noexcept { return mode_ != DragMode::None; }
	// 把当前选区从冻结的整屏图里裁出来；无有效选区/裁切失败时返回空图。
	core::CroppedImage cropSelection() const;

private:
	enum class DragMode { None, Selecting, Moving, Resizing };

	bool ensureRenderTarget();
	bool ensureTextResources();
	bool createBitmapFromCapture();
	void releaseBitmap();
	void releaseRenderTarget();
	void resetInteraction();
	void updateSelection(core::Point p);
	ToolbarAction toolbarButtonAt(core::Point p) const;
	bool pointInToolbar(core::Point p) const;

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
	ToolbarAction hovered_ = ToolbarAction::None;  // 当前悬停的工具条按钮

	// M3：已落定的标注（新截图开始时清空；绘制与输出合成共用这一份）。
	core::AnnotationList annotations_;
};

}  // namespace shotmark::platform::win32
