#include "shotmark/platform/win32/overlay.hpp"

#include <d2d1.h>
#include <d2d1helper.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstring>
#include <cwchar>

#include "shotmark/platform/win32/annotationRenderer.hpp"
#include "shotmark/platform/win32/windowPicker.hpp"

namespace shotmark::platform::win32 {
namespace {

// ---- 视觉与命中参数集中在这里，方便随时微调 ----
constexpr float kDimOpacity = 0.45f;        // 选区外遮罩透明度（U2）
constexpr float kBorderWidth = 1.0f;        // 选区边框线宽
constexpr int kHandleHitTolerance = 6;      // 边/角命中容差（两侧各延伸的像素）
constexpr float kHandleSize = 7.0f;         // 8 个手柄方块的视觉边长
constexpr float kHandleOutlineWidth = 1.0f;
constexpr float kHintFontSize = 14.0f;
constexpr float kHintPaddingX = 6.0f;
constexpr float kHintPaddingY = 3.0f;
constexpr float kHintGap = 4.0f;
constexpr float kHintCornerRadius = 4.0f;

const D2D1_COLOR_F kBorderColor = D2D1::ColorF(0x2F9BFF);
const D2D1_COLOR_F kHandleFillColor = D2D1::ColorF(0xFFFFFF);
const D2D1_COLOR_F kHintBackgroundColor = D2D1::ColorF(0x000000, 0.78f);
const D2D1_COLOR_F kHintTextColor = D2D1::ColorF(0xFFFFFF);
const D2D1_COLOR_F kHintSettledBackgroundColor = D2D1::ColorF(0xFFFFFF);
const D2D1_COLOR_F kHintSettledTextColor = D2D1::ColorF(0x000000);

// ---- 工具条（V4 / M3 第 3 步布局）：视觉与布局参数 ----
constexpr int kToolbarHeight = 36;
constexpr int kToolbarPaddingX = 6;
constexpr int kToolbarButtonSize = 28;
constexpr int kToolbarButtonGap = 2;
constexpr int kToolbarSeparatorMargin = 5;
constexpr int kToolbarSeparatorWidth = 1;
constexpr int kToolbarGap = 8;              // 工具条与选区底边的间隔
// 四组、13 个按钮：复制/保存 | 颜色/撤销/录像（占位置灰） | 六个工具 | 垃圾桶/红叉。
constexpr int kToolbarGroupCount = 4;
constexpr int kToolbarButtonCount = 13;
constexpr int kToolbarWidth =
	kToolbarPaddingX * 2 + kToolbarButtonSize * kToolbarButtonCount +
	kToolbarButtonGap * (kToolbarButtonCount - kToolbarGroupCount) +
	(kToolbarSeparatorMargin * 2 + kToolbarSeparatorWidth) * (kToolbarGroupCount - 1);
constexpr float kToolbarCornerRadius = 6.0f;
constexpr float kToolbarButtonCornerRadius = 4.0f;
constexpr float kIconStrokeWidth = 2.2f;

const D2D1_COLOR_F kToolbarBackgroundColor = D2D1::ColorF(0x1F1F1F, 0.95f);
const D2D1_COLOR_F kToolbarHoverColor = D2D1::ColorF(0x3A3A3A, 1.0f);
const D2D1_COLOR_F kToolbarActiveColor = D2D1::ColorF(0x2F6FBF, 1.0f);
const D2D1_COLOR_F kToolbarSeparatorColor = D2D1::ColorF(0x555555);
const D2D1_COLOR_F kCopyIconColor = D2D1::ColorF(0x34C759);
const D2D1_COLOR_F kSaveIconColor = D2D1::ColorF(0xFFFFFF);
const D2D1_COLOR_F kToolIconColor = D2D1::ColorF(0xFFFFFF);
const D2D1_COLOR_F kTrashIconColor = D2D1::ColorF(0xD0D0D0);
const D2D1_COLOR_F kCloseIconColor = D2D1::ColorF(0xFF453A);
const D2D1_COLOR_F kColorSwatchBorderColor = D2D1::ColorF(0xFFFFFF, 0.9f);
const D2D1_COLOR_F kDisabledIconColor = D2D1::ColorF(0x6A6A6A);

// ---- 调色板弹条（U11）：6 色横条 ----
constexpr int kPaletteSwatchSize = 20;
constexpr int kPaletteSwatchGap = 4;
constexpr int kPalettePadding = 6;
constexpr int kPaletteGap = 4;  // 与工具条的间隔
constexpr int kPaletteWidth = kPalettePadding * 2 + kPaletteSwatchSize * 6 + kPaletteSwatchGap * 5;
constexpr int kPaletteHeight = kPalettePadding * 2 + kPaletteSwatchSize;
constexpr core::Color kPaletteColors[6] = {
	core::kPaletteRed, core::kPaletteYellow, core::kPaletteGreen,
	core::kPaletteBlue, core::kPaletteWhite, core::kPaletteBlack};
const D2D1_COLOR_F kPaletteSelectedBorderColor = D2D1::ColorF(0x2F9BFF);

struct ToolbarGeometry {
	core::Rect bar;
	core::Rect copyButton;
	core::Rect saveButton;
	core::Rect undoButton;
	core::Rect colorButton;
	core::Rect recordButton;  // 录像：占位，置灰且不响应
	core::Rect rectButton;
	core::Rect ellipseButton;
	core::Rect arrowButton;
	core::Rect brushButton;
	core::Rect textButton;
	core::Rect mosaicButton;
	core::Rect trashButton;
	core::Rect closeButton;
	float separatorX[3]{};
};

struct PaletteGeometry {
	core::Rect bar;
	core::Rect swatch[6];
};

bool rectContains(const core::Rect& r, core::Point p)
{
	return p.x >= r.left && p.x < r.right && p.y >= r.top && p.y < r.bottom;
}

// 定位：默认在选区左下角向右延伸（左端对齐选区左边缘，越右顶到屏幕右边）；
// 默认在选区下方，越下顶到屏幕下边。
ToolbarGeometry computeToolbar(const core::Rect& selection, int screenWidth, int screenHeight)
{
	const int maxBarX = std::max(0, screenWidth - kToolbarWidth);
	const int barX = std::clamp(selection.left, 0, maxBarX);
	const int maxBarY = std::max(0, screenHeight - kToolbarHeight);
	const int barY = std::clamp(selection.bottom + kToolbarGap, 0, maxBarY);
	const int buttonY = barY + (kToolbarHeight - kToolbarButtonSize) / 2;

	ToolbarGeometry g{};
	g.bar = core::Rect{barX, barY, barX + kToolbarWidth, barY + kToolbarHeight};
	// 从左向右排：复制/保存 | 颜色/撤销/录像 | 马赛克、文字、画笔、箭头、椭圆、矩形 | 垃圾桶/红叉（叉叉最外侧）。
	int cursorX = barX + kToolbarPaddingX;
	const auto placeButton = [&](core::Rect& button) {
		button = core::Rect{cursorX, buttonY, cursorX + kToolbarButtonSize, buttonY + kToolbarButtonSize};
		cursorX += kToolbarButtonSize;
	};
	const auto gap = [&]() { cursorX += kToolbarButtonGap; };
	const auto separator = [&](int index) {
		cursorX += kToolbarSeparatorMargin;
		g.separatorX[index] = static_cast<float>(cursorX) + static_cast<float>(kToolbarSeparatorWidth) / 2.0f;
		cursorX += kToolbarSeparatorWidth + kToolbarSeparatorMargin;
	};

	placeButton(g.copyButton);
	gap();
	placeButton(g.saveButton);
	separator(0);

	placeButton(g.colorButton);
	gap();
	placeButton(g.undoButton);
	gap();
	placeButton(g.recordButton);
	separator(1);

	placeButton(g.mosaicButton);
	gap();
	placeButton(g.textButton);
	gap();
	placeButton(g.brushButton);
	gap();
	placeButton(g.arrowButton);
	gap();
	placeButton(g.ellipseButton);
	gap();
	placeButton(g.rectButton);
	separator(2);

	placeButton(g.trashButton);
	gap();
	placeButton(g.closeButton);
	return g;
}

PaletteGeometry computePalette(
	const ToolbarGeometry& toolbar, const core::Rect& colorButton, int screenWidth, int screenHeight)
{
	const int maxX = std::max(0, screenWidth - kPaletteWidth);
	const int x = std::clamp(colorButton.left, 0, maxX);
	int y = toolbar.bar.top - kPaletteGap - kPaletteHeight;
	if (y < 0) {
		y = toolbar.bar.bottom + kPaletteGap;  // 上方放不下就放到工具条下方
	}
	y = std::clamp(y, 0, std::max(0, screenHeight - kPaletteHeight));

	PaletteGeometry p{};
	p.bar = core::Rect{x, y, x + kPaletteWidth, y + kPaletteHeight};
	const int startX = x + kPalettePadding;
	const int swatchY = y + kPalettePadding;
	for (int i = 0; i < 6; ++i) {
		const int sx = startX + i * (kPaletteSwatchSize + kPaletteSwatchGap);
		p.swatch[i] = core::Rect{sx, swatchY, sx + kPaletteSwatchSize, swatchY + kPaletteSwatchSize};
	}
	return p;
}

const core::Rect* toolbarButtonRect(const ToolbarGeometry& g, ToolbarAction action)
{
	switch (action) {
	case ToolbarAction::Copy:
		return &g.copyButton;
	case ToolbarAction::Save:
		return &g.saveButton;
	case ToolbarAction::Undo:
		return &g.undoButton;
	case ToolbarAction::Color:
		return &g.colorButton;
	case ToolbarAction::Rectangle:
		return &g.rectButton;
	case ToolbarAction::Ellipse:
		return &g.ellipseButton;
	case ToolbarAction::Arrow:
		return &g.arrowButton;
	case ToolbarAction::Brush:
		return &g.brushButton;
	case ToolbarAction::Text:
		return &g.textButton;
	case ToolbarAction::Mosaic:
		return &g.mosaicButton;
	case ToolbarAction::Trash:
		return &g.trashButton;
	case ToolbarAction::Close:
		return &g.closeButton;
	default:
		return nullptr;
	}
}

bool isDrawingTool(ToolbarAction tool)
{
	return tool == ToolbarAction::Rectangle || tool == ToolbarAction::Ellipse ||
		tool == ToolbarAction::Arrow || tool == ToolbarAction::Brush || tool == ToolbarAction::Mosaic;
}

D2D1_RECT_F toRectF(const core::Rect& r)
{
	return D2D1::RectF(
		static_cast<float>(r.left), static_cast<float>(r.top),
		static_cast<float>(r.right), static_cast<float>(r.bottom));
}

D2D1_COLOR_F toD2DColor(core::Color color)
{
	return D2D1::ColorF(
		static_cast<float>((color >> 16) & 0xFFu) / 255.0f,
		static_cast<float>((color >> 8) & 0xFFu) / 255.0f,
		static_cast<float>(color & 0xFFu) / 255.0f,
		static_cast<float>((color >> 24) & 0xFFu) / 255.0f);
}

// 复制图标：绿色勾。
void drawCopyIcon(ID2D1RenderTarget* target, const D2D1_RECT_F& button, ID2D1SolidColorBrush* brush)
{
	const float cx = (button.left + button.right) / 2.0f;
	const float cy = (button.top + button.bottom) / 2.0f;
	target->DrawLine(
		D2D1::Point2F(cx - 5.0f, cy + 0.5f), D2D1::Point2F(cx - 1.5f, cy + 4.0f), brush, kIconStrokeWidth);
	target->DrawLine(
		D2D1::Point2F(cx - 1.5f, cy + 4.0f), D2D1::Point2F(cx + 5.5f, cy - 4.0f), brush, kIconStrokeWidth);
}

// 保存图标：向下箭头进托盘。
void drawSaveIcon(ID2D1RenderTarget* target, const D2D1_RECT_F& button, ID2D1SolidColorBrush* brush)
{
	const float cx = (button.left + button.right) / 2.0f;
	const float cy = (button.top + button.bottom) / 2.0f;
	target->DrawLine(D2D1::Point2F(cx, cy - 6.5f), D2D1::Point2F(cx, cy + 1.0f), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx - 3.8f, cy - 2.6f), D2D1::Point2F(cx, cy + 1.0f), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx + 3.8f, cy - 2.6f), D2D1::Point2F(cx, cy + 1.0f), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx - 6.0f, cy + 2.6f), D2D1::Point2F(cx - 6.0f, cy + 5.6f), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx - 6.0f, cy + 5.6f), D2D1::Point2F(cx + 6.0f, cy + 5.6f), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx + 6.0f, cy + 5.6f), D2D1::Point2F(cx + 6.0f, cy + 2.6f), brush, kIconStrokeWidth);
}

// 撤销图标：向左的弯箭头（↶）。
void drawUndoIcon(ID2D1RenderTarget* target, const D2D1_RECT_F& button, ID2D1SolidColorBrush* brush)
{
	const float cx = (button.left + button.right) / 2.0f;
	const float cy = (button.top + button.bottom) / 2.0f;
	target->DrawLine(D2D1::Point2F(cx - 6.5f, cy - 1.0f), D2D1::Point2F(cx - 1.5f, cy - 5.5f), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx - 6.5f, cy - 1.0f), D2D1::Point2F(cx - 1.5f, cy + 3.5f), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx - 6.5f, cy - 1.0f), D2D1::Point2F(cx + 0.5f, cy - 1.0f), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx + 0.5f, cy - 1.0f), D2D1::Point2F(cx + 4.5f, cy), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx + 4.5f, cy), D2D1::Point2F(cx + 5.5f, cy + 3.0f), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx + 5.5f, cy + 3.0f), D2D1::Point2F(cx + 3.0f, cy + 5.5f), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx + 3.0f, cy + 5.5f), D2D1::Point2F(cx - 0.5f, cy + 6.0f), brush, kIconStrokeWidth);
}

// 矩形工具图标：空心矩形。
void drawRectangleIcon(ID2D1RenderTarget* target, const D2D1_RECT_F& button, ID2D1SolidColorBrush* brush)
{
	const float cx = (button.left + button.right) / 2.0f;
	const float cy = (button.top + button.bottom) / 2.0f;
	target->DrawRectangle(D2D1::RectF(cx - 7.0f, cy - 5.5f, cx + 7.0f, cy + 5.5f), brush, 2.0f);
}

// 椭圆工具图标：空心椭圆。
void drawEllipseIcon(ID2D1RenderTarget* target, const D2D1_RECT_F& button, ID2D1SolidColorBrush* brush)
{
	const float cx = (button.left + button.right) / 2.0f;
	const float cy = (button.top + button.bottom) / 2.0f;
	target->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 7.0f, 5.5f), brush, 2.0f);
}

// 箭头工具图标：右上指向的斜箭头。
void drawArrowIcon(ID2D1RenderTarget* target, const D2D1_RECT_F& button, ID2D1SolidColorBrush* brush)
{
	const float cx = (button.left + button.right) / 2.0f;
	const float cy = (button.top + button.bottom) / 2.0f;
	target->DrawLine(D2D1::Point2F(cx - 6.0f, cy + 6.0f), D2D1::Point2F(cx + 5.0f, cy - 5.0f), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx + 5.0f, cy - 5.0f), D2D1::Point2F(cx - 1.2f, cy - 4.2f), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx + 5.0f, cy - 5.0f), D2D1::Point2F(cx + 4.2f, cy + 1.2f), brush, kIconStrokeWidth);
}

// 画笔工具图标：一条起伏折线，示意自由手绘。
void drawBrushIcon(ID2D1RenderTarget* target, const D2D1_RECT_F& button, ID2D1SolidColorBrush* brush)
{
	const float cx = (button.left + button.right) / 2.0f;
	const float cy = (button.top + button.bottom) / 2.0f;
	const float xs[5] = {-6.0f, -3.0f, 0.0f, 3.0f, 6.0f};
	const float ys[5] = {1.5f, -3.5f, 2.5f, -3.5f, 1.5f};
	for (int i = 1; i < 5; ++i) {
		target->DrawLine(
			D2D1::Point2F(cx + xs[i - 1], cy + ys[i - 1]), D2D1::Point2F(cx + xs[i], cy + ys[i]),
			brush, 1.8f);
	}
}

// 文字工具图标：字母 T。
void drawTextIcon(ID2D1RenderTarget* target, const D2D1_RECT_F& button, ID2D1SolidColorBrush* brush)
{
	const float cx = (button.left + button.right) / 2.0f;
	const float cy = (button.top + button.bottom) / 2.0f;
	target->DrawLine(D2D1::Point2F(cx - 6.0f, cy - 5.5f), D2D1::Point2F(cx + 6.0f, cy - 5.5f), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx, cy - 5.5f), D2D1::Point2F(cx, cy + 6.0f), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx - 3.0f, cy + 6.0f), D2D1::Point2F(cx + 3.0f, cy + 6.0f), brush, kIconStrokeWidth);
}

// 马赛克图标：2×2 棋盘格（左上/右下实心，另外两格空心）。
void drawMosaicIcon(ID2D1RenderTarget* target, const D2D1_RECT_F& button, ID2D1SolidColorBrush* brush)
{
	const float cx = (button.left + button.right) / 2.0f;
	const float cy = (button.top + button.bottom) / 2.0f;
	const float size = 6.0f;
	const float gap = 2.0f;
	const float x0 = cx - size - gap / 2.0f;
	const float y0 = cy - size - gap / 2.0f;
	const D2D1_RECT_F cells[4] = {
		D2D1::RectF(x0, y0, x0 + size, y0 + size),
		D2D1::RectF(x0 + size + gap, y0, x0 + 2.0f * size + gap, y0 + size),
		D2D1::RectF(x0, y0 + size + gap, x0 + size, y0 + 2.0f * size + gap),
		D2D1::RectF(x0 + size + gap, y0 + size + gap, x0 + 2.0f * size + gap, y0 + 2.0f * size + gap),
	};
	target->FillRectangle(cells[0], brush);
	target->FillRectangle(cells[3], brush);
	target->DrawRectangle(cells[1], brush, 1.5f);
	target->DrawRectangle(cells[2], brush, 1.5f);
}

// 录像图标：摄像机（机身 + 右侧镜头）。当前为置灰占位，不响应点击。
void drawRecordIcon(ID2D1RenderTarget* target, const D2D1_RECT_F& button, ID2D1SolidColorBrush* brush)
{
	const float cx = (button.left + button.right) / 2.0f;
	const float cy = (button.top + button.bottom) / 2.0f;
	target->DrawRectangle(D2D1::RectF(cx - 7.0f, cy - 4.0f, cx + 2.0f, cy + 4.0f), brush, 1.8f);
	target->DrawLine(D2D1::Point2F(cx + 2.0f, cy - 1.5f), D2D1::Point2F(cx + 7.0f, cy - 4.0f), brush, 1.8f);
	target->DrawLine(D2D1::Point2F(cx + 7.0f, cy - 4.0f), D2D1::Point2F(cx + 7.0f, cy + 4.0f), brush, 1.8f);
	target->DrawLine(D2D1::Point2F(cx + 7.0f, cy + 4.0f), D2D1::Point2F(cx + 2.0f, cy + 1.5f), brush, 1.8f);
}

// 垃圾桶图标：盖子 + 桶身 + 两条竖槽。
void drawTrashIcon(ID2D1RenderTarget* target, const D2D1_RECT_F& button, ID2D1SolidColorBrush* brush)
{
	const float cx = (button.left + button.right) / 2.0f;
	const float cy = (button.top + button.bottom) / 2.0f;
	target->DrawLine(D2D1::Point2F(cx - 6.0f, cy - 4.5f), D2D1::Point2F(cx + 6.0f, cy - 4.5f), brush, 1.8f);
	target->DrawLine(D2D1::Point2F(cx - 2.0f, cy - 4.5f), D2D1::Point2F(cx - 2.0f, cy - 6.5f), brush, 1.8f);
	target->DrawLine(D2D1::Point2F(cx - 2.0f, cy - 6.5f), D2D1::Point2F(cx + 2.0f, cy - 6.5f), brush, 1.8f);
	target->DrawLine(D2D1::Point2F(cx + 2.0f, cy - 6.5f), D2D1::Point2F(cx + 2.0f, cy - 4.5f), brush, 1.8f);
	target->DrawLine(D2D1::Point2F(cx - 4.5f, cy - 4.0f), D2D1::Point2F(cx - 3.5f, cy + 6.0f), brush, 1.8f);
	target->DrawLine(D2D1::Point2F(cx - 3.5f, cy + 6.0f), D2D1::Point2F(cx + 3.5f, cy + 6.0f), brush, 1.8f);
	target->DrawLine(D2D1::Point2F(cx + 3.5f, cy + 6.0f), D2D1::Point2F(cx + 4.5f, cy - 4.0f), brush, 1.8f);
	target->DrawLine(D2D1::Point2F(cx - 1.5f, cy - 1.0f), D2D1::Point2F(cx - 1.2f, cy + 3.5f), brush, 1.6f);
	target->DrawLine(D2D1::Point2F(cx + 1.5f, cy - 1.0f), D2D1::Point2F(cx + 1.2f, cy + 3.5f), brush, 1.6f);
}

// 退出图标：红色叉。
void drawCloseIcon(ID2D1RenderTarget* target, const D2D1_RECT_F& button, ID2D1SolidColorBrush* brush)
{
	const float cx = (button.left + button.right) / 2.0f;
	const float cy = (button.top + button.bottom) / 2.0f;
	target->DrawLine(D2D1::Point2F(cx - 5.5f, cy - 5.5f), D2D1::Point2F(cx + 5.5f, cy + 5.5f), brush, kIconStrokeWidth);
	target->DrawLine(D2D1::Point2F(cx + 5.5f, cy - 5.5f), D2D1::Point2F(cx - 5.5f, cy + 5.5f), brush, kIconStrokeWidth);
}

// 颜色按钮：当前颜色实心色块 + 浅色描边（深色/白色时也能看出边界）。
void drawColorSwatch(
	ID2D1RenderTarget* target,
	const D2D1_RECT_F& button,
	ID2D1SolidColorBrush* fillBrush,
	ID2D1SolidColorBrush* borderBrush)
{
	const float cx = (button.left + button.right) / 2.0f;
	const float cy = (button.top + button.bottom) / 2.0f;
	const D2D1_ROUNDED_RECT swatch =
		D2D1::RoundedRect(D2D1::RectF(cx - 8.0f, cy - 8.0f, cx + 8.0f, cy + 8.0f), 3.0f, 3.0f);
	target->FillRoundedRectangle(swatch, fillBrush);
	target->DrawRoundedRectangle(swatch, borderBrush, 1.0f);
}

// 调色板弹条：圆角底框 + 6 个色块；当前色用蓝框标出。
void drawPalettePopup(ID2D1RenderTarget* target, const PaletteGeometry& p, core::Color currentColor)
{
	ID2D1SolidColorBrush* background = nullptr;
	if (SUCCEEDED(target->CreateSolidColorBrush(kToolbarBackgroundColor, &background))) {
		target->FillRoundedRectangle(
			D2D1::RoundedRect(toRectF(p.bar), kToolbarCornerRadius, kToolbarCornerRadius), background);
		background->Release();
	}
	for (int i = 0; i < 6; ++i) {
		const core::Color color = kPaletteColors[i];
		const D2D1_ROUNDED_RECT rect = D2D1::RoundedRect(toRectF(p.swatch[i]), 3.0f, 3.0f);
		ID2D1SolidColorBrush* fill = nullptr;
		if (SUCCEEDED(target->CreateSolidColorBrush(toD2DColor(color), &fill))) {
			target->FillRoundedRectangle(rect, fill);
			fill->Release();
		}
		const bool selected = (color == currentColor);
		ID2D1SolidColorBrush* border = nullptr;
		if (SUCCEEDED(target->CreateSolidColorBrush(
				selected ? kPaletteSelectedBorderColor : kColorSwatchBorderColor, &border))) {
			target->DrawRoundedRectangle(rect, border, selected ? 2.0f : 1.0f);
			border->Release();
		}
	}
}

// 文字输入子窗口：ESC 转给父窗口（退出截图），其余消息交回 EDIT 默认处理（含 Enter 换行与 IME）。
WNDPROC g_editOldProc = nullptr;
HDC g_editBgDc = nullptr;                  // 文字输入框背景：冻结原图对应区域的 32 位 DIB
HBITMAP g_editBgBitmap = nullptr;
HGDIOBJ g_editBgOldBitmap = nullptr;
int g_editBgWidth = 0;
int g_editBgHeight = 0;

void destroyEditBackground()
{
	if (g_editBgDc != nullptr) {
		if (g_editBgOldBitmap != nullptr) {
			SelectObject(g_editBgDc, g_editBgOldBitmap);
			g_editBgOldBitmap = nullptr;
		}
		DeleteDC(g_editBgDc);
		g_editBgDc = nullptr;
	}
	if (g_editBgBitmap != nullptr) {
		DeleteObject(g_editBgBitmap);
		g_editBgBitmap = nullptr;
	}
	g_editBgWidth = 0;
	g_editBgHeight = 0;
}

// 把预先做好的背景 DIB 以 1:1 贴到 EDIT 的设备上下文（坐标从 (0,0) 起，不涉及源图偏移）。
void paintEditBackground(HWND hwnd)
{
	if (g_editBgDc == nullptr || g_editBgWidth <= 0 || g_editBgHeight <= 0) {
		return;
	}
	HDC hdc = GetDC(hwnd);
	if (hdc == nullptr) {
		return;
	}
	BitBlt(hdc, 0, 0, g_editBgWidth, g_editBgHeight, g_editBgDc, 0, 0, SRCCOPY);
	ReleaseDC(hwnd, hdc);
}

LRESULT CALLBACK editSubclassProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	if (message == WM_KEYDOWN && wParam == VK_ESCAPE) {
		PostMessageW(GetParent(hwnd), WM_KEYDOWN, VK_ESCAPE, 0);
		return 0;
	}
	if (message == WM_ERASEBKGND) {
		return 1;  // 不擦背景：由 WM_PAINT 从冻结原图重画
	}
	if (message == WM_PAINT) {
		paintEditBackground(hwnd);
		return CallWindowProcW(g_editOldProc, hwnd, message, wParam, lParam);
	}
	return CallWindowProcW(g_editOldProc, hwnd, message, wParam, lParam);
}

HCURSOR cursorForTarget(core::HitTarget target)
{
	switch (target) {
	case core::HitTarget::Top:
	case core::HitTarget::Bottom:
		return LoadCursorW(nullptr, IDC_SIZENS);
	case core::HitTarget::Left:
	case core::HitTarget::Right:
		return LoadCursorW(nullptr, IDC_SIZEWE);
	case core::HitTarget::TopLeft:
	case core::HitTarget::BottomRight:
		return LoadCursorW(nullptr, IDC_SIZENWSE);
	case core::HitTarget::TopRight:
	case core::HitTarget::BottomLeft:
		return LoadCursorW(nullptr, IDC_SIZENESW);
	case core::HitTarget::Inside:
		return LoadCursorW(nullptr, IDC_SIZEALL);
	default:
		return LoadCursorW(nullptr, IDC_CROSS);
	}
}

}  // namespace

Overlay::~Overlay()
{
	releaseBitmap();
	releaseRenderTarget();
	if (textFormat_ != nullptr) {
		textFormat_->Release();
		textFormat_ = nullptr;
	}
	if (writeFactory_ != nullptr) {
		writeFactory_->Release();
		writeFactory_ = nullptr;
	}
	if (factory_ != nullptr) {
		factory_->Release();
		factory_ = nullptr;
	}
}

bool Overlay::capture(HWND hwnd)
{
	hwnd_ = hwnd;
	resetInteraction();
	annotations_.clear();
	releaseBitmap();
	capture_.release();

	if (!ensureRenderTarget()) {
		return false;
	}
	if (!capture_.capture()) {
		return false;
	}
	return createBitmapFromCapture();
}

void Overlay::clear()
{
	resetInteraction();  // 先销毁文字输入子窗口，再释放它作为背景依赖的抓屏像素
	annotations_.clear();
	releaseBitmap();
	capture_.release();
}

void Overlay::resetInteraction()
{
	if (editHwnd_ != nullptr) {
		finishTextInput(false);  // 取消未完成的文字输入，不生成标注
	}
	mode_ = DragMode::None;
	hasSelection_ = false;
	selection_ = {};
	dragStart_ = {};
	dragOrigin_ = {};
	handle_ = core::HitTarget::None;
	hovered_ = ToolbarAction::None;
	activeTool_ = ToolbarAction::None;
	paletteOpen_ = false;
	drawStart_ = {};
	preview_ = {};
	hasPreview_ = false;
	hasHoverWindow_ = false;
	hoverWindow_ = {};
	hasPressWindow_ = false;
	pressWindow_ = {};
}

void Overlay::updateSelection(core::Point p)
{
	if (!capture_.valid()) {
		return;
	}
	const int screenWidth = capture_.width();
	const int screenHeight = capture_.height();
	switch (mode_) {
	case DragMode::Selecting: {
		const core::Rect r = core::clampRect(core::normalizeRect(dragStart_, p), screenWidth, screenHeight);
		selection_ = r;
		hasSelection_ = core::isValidSelection(r);
		break;
	}
	case DragMode::Moving: {
		const int dx = p.x - dragStart_.x;
		const int dy = p.y - dragStart_.y;
		const core::Rect moved = core::moveSelection(dragOrigin_, dx, dy, screenWidth, screenHeight);
		// 选区整体移动时标注同步平移（按实际生效的位移，越界夹紧时不漂移）。
		annotations_.translateAll(moved.left - selection_.left, moved.top - selection_.top);
		selection_ = moved;
		hasSelection_ = true;
		break;
	}
	case DragMode::Resizing:
		selection_ = core::resizeSelection(dragOrigin_, handle_, p, screenWidth, screenHeight);
		hasSelection_ = true;
		break;
	case DragMode::Drawing:
	case DragMode::None:
		break;
	}
}

ToolbarAction Overlay::toolbarButtonAt(core::Point p) const
{
	if (!capture_.valid() || !hasSelection_ || mode_ != DragMode::None) {
		return ToolbarAction::None;
	}
	const ToolbarGeometry g = computeToolbar(selection_, capture_.width(), capture_.height());
	if (rectContains(g.copyButton, p)) {
		return ToolbarAction::Copy;
	}
	if (rectContains(g.saveButton, p)) {
		return ToolbarAction::Save;
	}
	if (rectContains(g.undoButton, p)) {
		return annotations_.empty() ? ToolbarAction::None : ToolbarAction::Undo;
	}
	if (rectContains(g.colorButton, p)) {
		return ToolbarAction::Color;
	}
	if (rectContains(g.rectButton, p)) {
		return ToolbarAction::Rectangle;
	}
	if (rectContains(g.ellipseButton, p)) {
		return ToolbarAction::Ellipse;
	}
	if (rectContains(g.arrowButton, p)) {
		return ToolbarAction::Arrow;
	}
	if (rectContains(g.brushButton, p)) {
		return ToolbarAction::Brush;
	}
	if (rectContains(g.textButton, p)) {
		return ToolbarAction::Text;
	}
	if (rectContains(g.mosaicButton, p)) {
		return ToolbarAction::Mosaic;
	}
	if (rectContains(g.trashButton, p)) {
		return annotations_.empty() ? ToolbarAction::None : ToolbarAction::Trash;
	}
	if (rectContains(g.closeButton, p)) {
		return ToolbarAction::Close;
	}
	return ToolbarAction::None;
}

bool Overlay::pointInToolbar(core::Point p) const
{
	if (!capture_.valid() || !hasSelection_ || mode_ != DragMode::None) {
		return false;
	}
	const ToolbarGeometry g = computeToolbar(selection_, capture_.width(), capture_.height());
	return rectContains(g.bar, p);
}

int Overlay::paletteSwatchAt(core::Point p) const
{
	if (!paletteOpen_ || !capture_.valid() || !hasSelection_ || mode_ != DragMode::None) {
		return -1;
	}
	const ToolbarGeometry g = computeToolbar(selection_, capture_.width(), capture_.height());
	const PaletteGeometry pal = computePalette(g, g.colorButton, capture_.width(), capture_.height());
	for (int i = 0; i < 6; ++i) {
		if (rectContains(pal.swatch[i], p)) {
			return i;
		}
	}
	return -1;
}

bool Overlay::pointInPalette(core::Point p) const
{
	if (!paletteOpen_ || !capture_.valid() || !hasSelection_ || mode_ != DragMode::None) {
		return false;
	}
	const ToolbarGeometry g = computeToolbar(selection_, capture_.width(), capture_.height());
	const PaletteGeometry pal = computePalette(g, g.colorButton, capture_.width(), capture_.height());
	return rectContains(pal.bar, p);
}

ToolbarAction Overlay::onMouseDown(core::Point p)
{
	if (!capture_.valid() || mode_ != DragMode::None) {
		return ToolbarAction::None;
	}

	// 文字输入中：任意点击先提交文字；点空白消费这次点击，点工具条则继续处理按钮。
	if (editHwnd_ != nullptr) {
		finishTextInput(true);
		if (!hasSelection_ || !pointInToolbar(p)) {
			return ToolbarAction::None;
		}
	}

	// 调色板：点色块选色并收起；点条外先收起，再按原逻辑处理这次点击（再点颜色按钮只收起）。
	if (paletteOpen_) {
		const int swatch = paletteSwatchAt(p);
		if (swatch >= 0) {
			currentColor_ = kPaletteColors[swatch];
			paletteOpen_ = false;
			hovered_ = ToolbarAction::None;
			return ToolbarAction::Color;
		}
		if (pointInPalette(p)) {
			// 点在调色板底框空白处：只收起，不往下穿透。
			paletteOpen_ = false;
			hovered_ = ToolbarAction::None;
			return ToolbarAction::None;
		}
		const bool onColorButton = hasSelection_ && pointInToolbar(p) &&
			toolbarButtonAt(p) == ToolbarAction::Color;
		paletteOpen_ = false;
		hovered_ = onColorButton ? ToolbarAction::Color : ToolbarAction::None;
		if (onColorButton) {
			return ToolbarAction::Color;
		}
	}

	if (hasSelection_) {
		if (pointInToolbar(p)) {
			// 点在工具条上：返回按钮动作，其余空白/分隔线/禁用按钮吞掉不处理。
			const ToolbarAction action = toolbarButtonAt(p);
			hovered_ = action;
			switch (action) {
			case ToolbarAction::Copy:
			case ToolbarAction::Save:
			case ToolbarAction::Close:
				return action;  // 由 app 执行
			case ToolbarAction::Undo:
				annotations_.undo();
				return action;
			case ToolbarAction::Color:
				paletteOpen_ = !paletteOpen_;
				return action;
			case ToolbarAction::Rectangle:
			case ToolbarAction::Ellipse:
			case ToolbarAction::Arrow:
			case ToolbarAction::Brush:
			case ToolbarAction::Text:
			case ToolbarAction::Mosaic:
				activeTool_ = (activeTool_ == action) ? ToolbarAction::None : action;
				return action;
			case ToolbarAction::Trash:
				annotations_.clear();
				return action;
			default:
				return ToolbarAction::None;
			}
		}

		const core::HitTarget target = core::hitTestSelection(selection_, p, kHandleHitTolerance);
		if (activeTool_ != ToolbarAction::None) {
			if (target != core::HitTarget::None && target != core::HitTarget::Inside) {
				// 工具激活时手柄/边框仍可调整选区。
				mode_ = DragMode::Resizing;
				handle_ = target;
				dragStart_ = p;
				dragOrigin_ = selection_;
				hovered_ = ToolbarAction::None;
				return ToolbarAction::None;
			}
			if (target == core::HitTarget::Inside && activeTool_ == ToolbarAction::Text) {
				startTextInput(p);
				hovered_ = ToolbarAction::None;
				return ToolbarAction::None;
			}
			if (target == core::HitTarget::Inside && isDrawingTool(activeTool_)) {
				mode_ = DragMode::Drawing;
				drawStart_ = p;
				preview_ = {};
				hasPreview_ = false;
				updateAnnotationPreview(p);
				hovered_ = ToolbarAction::None;
				return ToolbarAction::None;
			}
			if (target == core::HitTarget::None) {
				// 工具激活时点选区外空白：取消激活，不重新框选。
				activeTool_ = ToolbarAction::None;
			}
			return ToolbarAction::None;
		}

		if (target == core::HitTarget::Inside) {
			mode_ = DragMode::Moving;
			dragStart_ = p;
			dragOrigin_ = selection_;
			hovered_ = ToolbarAction::None;
			return ToolbarAction::None;
		}
		if (target != core::HitTarget::None) {
			mode_ = DragMode::Resizing;
			handle_ = target;
			dragStart_ = p;
			dragOrigin_ = selection_;
			hovered_ = ToolbarAction::None;
			return ToolbarAction::None;
		}
		// 点空白：丢弃旧选区（连同旧标注/工具状态），以该点为起点重新框选。
	}
	// M4 窗口点选：自动生成选区只在无选区空闲态触发——记下按下点所在的候选窗口；
	// 松开时若没拖出 ≥3×3 的选区（视为点击），就把它当作选区。拖动超过 3×3 仍是自由框选。
	// 已有选区时点外部空白（含另一个窗口）是丢弃旧选区重新框选：不记候选、不自动选窗口。
	hasHoverWindow_ = false;
	hoverWindow_ = {};
	hasPressWindow_ = false;
	pressWindow_ = {};
	if (!hasSelection_) {
		if (const std::optional<core::Rect> candidate = windowRectAt(p)) {
			const core::Rect clamped = core::clampRect(*candidate, capture_.width(), capture_.height());
			if (core::isValidSelection(clamped)) {
				pressWindow_ = clamped;
				hasPressWindow_ = true;
			}
		}
	}
	mode_ = DragMode::Selecting;
	dragStart_ = p;
	hasSelection_ = false;
	selection_ = {};
	handle_ = core::HitTarget::None;
	hovered_ = ToolbarAction::None;
	activeTool_ = ToolbarAction::None;
	paletteOpen_ = false;
	hasPreview_ = false;
	preview_ = {};
	annotations_.clear();
	return ToolbarAction::None;
}

bool Overlay::onMouseMove(core::Point p)
{
	if (mode_ == DragMode::Drawing) {
		updateAnnotationPreview(p);
		return true;
	}
	if (mode_ != DragMode::None) {
		updateSelection(p);
		return true;
	}
	const bool hoverChanged = updateHoverWindow(p);
	const ToolbarAction hovered = toolbarButtonAt(p);
	if (hovered != hovered_) {
		hovered_ = hovered;
		return true;
	}
	return hoverChanged;
}

bool Overlay::updateHoverWindow(core::Point p)
{
	const bool hadHover = hasHoverWindow_;
	const core::Rect previous = hoverWindow_;
	hasHoverWindow_ = false;
	hoverWindow_ = {};
	if (!hasSelection_) {
		if (const std::optional<core::Rect> candidate = windowRectAt(p)) {
			const core::Rect clamped = core::clampRect(*candidate, capture_.width(), capture_.height());
			if (core::isValidSelection(clamped)) {
				hoverWindow_ = clamped;
				hasHoverWindow_ = true;
			}
		}
	}
	return hadHover != hasHoverWindow_ || !(hoverWindow_ == previous);
}

void Overlay::onMouseUp(core::Point p)
{
	if (mode_ == DragMode::None) {
		return;
	}
	if (mode_ == DragMode::Drawing) {
		finishAnnotation(p);
		mode_ = DragMode::None;
		handle_ = core::HitTarget::None;
		hovered_ = ToolbarAction::None;
		return;
	}
	updateSelection(p);
	if (mode_ == DragMode::Selecting && !core::isValidSelection(selection_)) {
		// 松开时仍小于 3×3：视为点击。M4 起有候选窗口就选中它；没有候选（桌面/任务栏）则不留下选区。
		if (hasPressWindow_) {
			selection_ = pressWindow_;
			hasSelection_ = true;
		} else {
			hasSelection_ = false;
			selection_ = {};
		}
	} else {
		hasSelection_ = true;
	}
	hasPressWindow_ = false;
	pressWindow_ = {};
	mode_ = DragMode::None;
	handle_ = core::HitTarget::None;
	hovered_ = ToolbarAction::None;
}

HCURSOR Overlay::cursorAt(core::Point p) const
{
	if (mode_ == DragMode::Moving) {
		return cursorForTarget(core::HitTarget::Inside);
	}
	if (mode_ == DragMode::Resizing) {
		return cursorForTarget(handle_);
	}
	if (mode_ == DragMode::Selecting) {
		return cursorForTarget(core::HitTarget::None);
	}
	if (mode_ == DragMode::Drawing) {
		return LoadCursorW(nullptr, IDC_CROSS);
	}
	if (hasSelection_) {
		if (paletteOpen_) {
			if (paletteSwatchAt(p) >= 0) {
				return LoadCursorW(nullptr, IDC_HAND);
			}
			if (pointInPalette(p)) {
				return LoadCursorW(nullptr, IDC_ARROW);
			}
		}
		if (pointInToolbar(p)) {
			return LoadCursorW(
				nullptr, toolbarButtonAt(p) != ToolbarAction::None ? IDC_HAND : IDC_ARROW);
		}
		const core::HitTarget target = core::hitTestSelection(selection_, p, kHandleHitTolerance);
		if (activeTool_ != ToolbarAction::None) {
			if (target != core::HitTarget::None && target != core::HitTarget::Inside) {
				return cursorForTarget(target);
			}
			if (target == core::HitTarget::Inside) {
				return LoadCursorW(nullptr, activeTool_ == ToolbarAction::Text ? IDC_IBEAM : IDC_CROSS);
			}
			return LoadCursorW(nullptr, IDC_ARROW);
		}
		return cursorForTarget(target);
	}
	return cursorForTarget(core::HitTarget::None);
}

void Overlay::updateAnnotationPreview(core::Point p)
{
	if (!hasSelection_) {
		hasPreview_ = false;
		return;
	}
	switch (activeTool_) {
	case ToolbarAction::Rectangle:
	case ToolbarAction::Ellipse:
	case ToolbarAction::Mosaic: {
		const core::Rect r = core::normalizeAndClampRect(drawStart_, p, selection_);
		preview_ = {};
		if (activeTool_ == ToolbarAction::Rectangle) {
			preview_.kind = core::AnnotationKind::Rectangle;
		} else if (activeTool_ == ToolbarAction::Ellipse) {
			preview_.kind = core::AnnotationKind::Ellipse;
		} else {
			preview_.kind = core::AnnotationKind::Mosaic;
		}
		preview_.color = currentColor_;
		preview_.rect = r;
		hasPreview_ = r.right > r.left && r.bottom > r.top;
		break;
	}
	case ToolbarAction::Arrow: {
		const core::Point tail = core::clampPointToSelection(drawStart_, selection_);
		const core::Point tip = core::clampPointToSelection(p, selection_);
		preview_ = {};
		preview_.kind = core::AnnotationKind::Arrow;
		preview_.color = currentColor_;
		preview_.tail = tail;
		preview_.tip = tip;
		hasPreview_ = tip.x != tail.x || tip.y != tail.y;
		break;
	}
	case ToolbarAction::Brush: {
		const core::Point point = core::clampPointToSelection(p, selection_);
		if (preview_.kind != core::AnnotationKind::Brush || preview_.points.empty()) {
			preview_ = {};
			preview_.kind = core::AnnotationKind::Brush;
			preview_.color = currentColor_;
		}
		if (preview_.points.empty() || !(preview_.points.back() == point)) {
			preview_.points.push_back(point);
		}
		hasPreview_ = !preview_.points.empty();
		break;
	}
	default:
		hasPreview_ = false;
		break;
	}
}

void Overlay::finishAnnotation(core::Point p)
{
	updateAnnotationPreview(p);
	if (!hasPreview_) {
		hasPreview_ = false;
		preview_ = {};
		return;
	}
	switch (activeTool_) {
	case ToolbarAction::Rectangle:
	case ToolbarAction::Ellipse:
	case ToolbarAction::Mosaic: {
		if (preview_.rect.right <= preview_.rect.left || preview_.rect.bottom <= preview_.rect.top ||
			!core::isValidSelection(preview_.rect)) {
			break;  // 小于 3×3 视为点错
		}
		annotations_.add(preview_);
		break;
	}
	case ToolbarAction::Arrow: {
		const int dx = preview_.tip.x - preview_.tail.x;
		const int dy = preview_.tip.y - preview_.tail.y;
		if (static_cast<long long>(dx) * dx + static_cast<long long>(dy) * dy < 9) {
			break;  // 长度 < 3px 视为点错
		}
		annotations_.add(preview_);
		break;
	}
	case ToolbarAction::Brush:
		if (!preview_.points.empty()) {
			annotations_.add(preview_);
		}
		break;
	default:
		break;
	}
	hasPreview_ = false;
	preview_ = {};
}

bool Overlay::startTextInput(core::Point anchor)
{
	if (hwnd_ == nullptr || editHwnd_ != nullptr || !hasSelection_ ||
		capture_.width() <= 0 || capture_.height() <= 0) {
		return false;
	}
	textAnchor_ = core::clampPointToSelection(anchor, selection_);
	textColor_ = currentColor_;

	// 输入框限制在选区内：背景从冻结原图取，选区外是变暗遮罩，不能直接复用原图。
	const int width = std::max(1, std::min(320, selection_.right - textAnchor_.x));
	const int height = std::max(1, std::min(90, selection_.bottom - textAnchor_.y));
	// 预先把冻结原图中对应输入框位置的区域复制成一块独立的 32 位 DIB，重绘时原位贴回背景。
	destroyEditBackground();
	BITMAPINFO bgInfo{};
	bgInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bgInfo.bmiHeader.biWidth = width;
	bgInfo.bmiHeader.biHeight = -height;  // top-down
	bgInfo.bmiHeader.biPlanes = 1;
	bgInfo.bmiHeader.biBitCount = 32;
	bgInfo.bmiHeader.biCompression = BI_RGB;
	void* bgBits = nullptr;
	g_editBgDc = CreateCompatibleDC(nullptr);
	if (g_editBgDc != nullptr) {
		g_editBgBitmap = CreateDIBSection(g_editBgDc, &bgInfo, DIB_RGB_COLORS, &bgBits, nullptr, 0);
	}
	if (g_editBgDc == nullptr || g_editBgBitmap == nullptr || bgBits == nullptr) {
		destroyEditBackground();
		return false;
	}
	const unsigned char* capturePixels = static_cast<const unsigned char*>(capture_.pixels());
	const std::size_t pitch = capture_.pitch();
	unsigned char* dst = static_cast<unsigned char*>(bgBits);
	for (int row = 0; row < height; ++row) {
		std::memcpy(
			dst + static_cast<std::size_t>(row) * static_cast<std::size_t>(width) * 4u,
			capturePixels + static_cast<std::size_t>(textAnchor_.y + row) * pitch +
				static_cast<std::size_t>(textAnchor_.x) * 4u,
			static_cast<std::size_t>(width) * 4u);
	}
	g_editBgOldBitmap = SelectObject(g_editBgDc, g_editBgBitmap);
	g_editBgWidth = width;
	g_editBgHeight = height;

	editFont_ = CreateFontW(
		-20, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
		L"Microsoft YaHei");
	const DWORD style = WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOHSCROLL |
		ES_WANTRETURN | ES_LEFT | ES_NOHIDESEL;
	editHwnd_ = CreateWindowExW(
		0, L"EDIT", L"", style, textAnchor_.x, textAnchor_.y, width, height,
		hwnd_, nullptr, GetModuleHandleW(nullptr), nullptr);
	if (editHwnd_ == nullptr) {
		destroyEditBackground();
		if (editFont_ != nullptr) {
			DeleteObject(editFont_);
			editFont_ = nullptr;
		}
		return false;
	}
	if (editFont_ != nullptr) {
		SendMessageW(editHwnd_, WM_SETFONT, reinterpret_cast<WPARAM>(editFont_), TRUE);
	}
	SendMessageW(editHwnd_, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(0, 0));
	g_editOldProc = reinterpret_cast<WNDPROC>(
		SetWindowLongPtrW(editHwnd_, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(editSubclassProc)));
	SetFocus(editHwnd_);
	return true;
}

void Overlay::finishTextInput(bool commit)
{
	if (editHwnd_ == nullptr) {
		return;
	}
	std::wstring text;
	if (commit) {
		const int length = GetWindowTextLengthW(editHwnd_);
		if (length > 0) {
			std::vector<wchar_t> buffer(static_cast<std::size_t>(length) + 1u, L'\0');
			const int copied = GetWindowTextW(editHwnd_, buffer.data(), length + 1);
			if (copied > 0) {
				text.assign(buffer.data(), static_cast<std::size_t>(copied));
				text = core::normalizeNewlines(text);
			}
		}
	}
	DestroyWindow(editHwnd_);
	editHwnd_ = nullptr;
	destroyEditBackground();
	if (editFont_ != nullptr) {
		DeleteObject(editFont_);
		editFont_ = nullptr;
	}
	if (commit && !text.empty()) {
		core::Annotation annotation{};
		annotation.kind = core::AnnotationKind::Text;
		annotation.color = textColor_;
		annotation.anchor = textAnchor_;
		annotation.text = text;
		annotations_.add(annotation);
	}
	if (commit && hwnd_ != nullptr && IsWindow(hwnd_)) {
		SetFocus(hwnd_);
	}
}

bool Overlay::handleCtlColorEdit(WPARAM wParam, LPARAM lParam, LRESULT& result)
{
	if (editHwnd_ == nullptr || reinterpret_cast<HWND>(lParam) != editHwnd_) {
		return false;
	}
	HDC hdc = reinterpret_cast<HDC>(wParam);
	if (hdc == nullptr) {
		return false;
	}
	SetBkMode(hdc, TRANSPARENT);
	const core::Color color = textColor_;
	SetTextColor(
		hdc,
		RGB(static_cast<BYTE>((color >> 16) & 0xFFu),
			static_cast<BYTE>((color >> 8) & 0xFFu),
			static_cast<BYTE>(color & 0xFFu)));
	result = reinterpret_cast<LRESULT>(GetStockObject(HOLLOW_BRUSH));
	return true;
}

bool Overlay::undoAnnotation()
{
	if (mode_ != DragMode::None) {
		return false;
	}
	return annotations_.undo();
}

bool Overlay::cancelActiveTool()
{
	if (editHwnd_ != nullptr) {
		finishTextInput(false);  // 丢弃未提交文字，不生成标注
		if (hwnd_ != nullptr && IsWindow(hwnd_)) {
			SetFocus(hwnd_);
		}
	}
	if (activeTool_ == ToolbarAction::None) {
		return false;
	}
	if (mode_ != DragMode::None) {
		// 取消进行中的绘制/调整，停在当前选区状态。
		if (GetCapture() == hwnd_) {
			ReleaseCapture();
		}
		mode_ = DragMode::None;
		handle_ = core::HitTarget::None;
		hasPreview_ = false;
		preview_ = {};
		if (!core::isValidSelection(selection_)) {
			hasSelection_ = false;
			selection_ = {};
		}
	}
	activeTool_ = ToolbarAction::None;
	hovered_ = ToolbarAction::None;
	return true;
}

core::CroppedImage Overlay::cropSelection() const
{
	if (!capture_.valid() || !hasSelection_ || !core::isValidSelection(selection_)) {
		return {};
	}
	if (factory_ == nullptr) {
		return {};
	}
	const int width = selection_.right - selection_.left;
	const int height = selection_.bottom - selection_.top;
	if (width <= 0 || height <= 0) {
		return {};
	}

	using Microsoft::WRL::ComPtr;
	const core::ImageView source{
		static_cast<const unsigned char*>(capture_.pixels()),
		capture_.width(),
		capture_.height(),
		capture_.pitch()};

	// 输出合成（R10）：冻结原图 + 标注画到 WIC 位图渲染目标，再按选区尺寸拷出像素。
	ComPtr<IWICImagingFactory> wicFactory;
	HRESULT hr = CoCreateInstance(
		CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
		IID_PPV_ARGS(wicFactory.GetAddressOf()));
	if (FAILED(hr)) {
		return {};
	}
	ComPtr<IWICBitmap> wicBitmap;
	hr = wicFactory->CreateBitmap(
		static_cast<UINT>(width), static_cast<UINT>(height),
		GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, wicBitmap.GetAddressOf());
	if (FAILED(hr)) {
		return {};
	}
	const D2D1_RENDER_TARGET_PROPERTIES rtProps = D2D1::RenderTargetProperties(
		D2D1_RENDER_TARGET_TYPE_DEFAULT,
		D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
		96.0f, 96.0f);
	ComPtr<ID2D1RenderTarget> target;
	hr = factory_->CreateWicBitmapRenderTarget(wicBitmap.Get(), rtProps, target.GetAddressOf());
	if (FAILED(hr)) {
		return {};
	}

	// 抓屏像素 alpha 可能不是 255（GDI 回退），按不透明画到目标上。
	const D2D1_BITMAP_PROPERTIES baseProps = D2D1::BitmapProperties(
		D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96.0f, 96.0f);
	ComPtr<ID2D1Bitmap> baseBitmap;
	hr = target->CreateBitmap(
		D2D1::SizeU(static_cast<UINT32>(capture_.width()), static_cast<UINT32>(capture_.height())),
		capture_.pixels(), capture_.pitch(), baseProps, baseBitmap.GetAddressOf());
	if (FAILED(hr)) {
		return {};
	}

	target->BeginDraw();
	target->SetTransform(D2D1::Matrix3x2F::Translation(
		-static_cast<float>(selection_.left), -static_cast<float>(selection_.top)));
	target->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 1.0f));
	target->DrawBitmap(
		baseBitmap.Get(),
		D2D1::RectF(0.0f, 0.0f, static_cast<float>(capture_.width()), static_cast<float>(capture_.height())),
		1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
	drawAnnotations(target.Get(), annotations_.items(), source);
	hr = target->EndDraw();
	if (FAILED(hr)) {
		return {};
	}

	core::CroppedImage result;
	result.width = width;
	result.height = height;
	result.pixels.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);
	const WICRect copyRect{0, 0, width, height};
	hr = wicBitmap->CopyPixels(
		&copyRect, static_cast<UINT>(width) * 4u,
		static_cast<UINT>(result.pixels.size()), result.pixels.data());
	if (FAILED(hr)) {
		return {};
	}
	return result;
}

void Overlay::paint()
{
	if (hwnd_ == nullptr || !capture_.valid()) {
		return;
	}
	if (!ensureRenderTarget()) {
		return;
	}
	if (bitmap_ == nullptr && !createBitmapFromCapture()) {
		return;
	}

	const float screenWidth = static_cast<float>(capture_.width());
	const float screenHeight = static_cast<float>(capture_.height());

	renderTarget_->BeginDraw();
	renderTarget_->SetTransform(D2D1::Matrix3x2F::Identity());

	const D2D1_RECT_F full = D2D1::RectF(0.0f, 0.0f, screenWidth, screenHeight);
	renderTarget_->DrawBitmap(bitmap_, full, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);

	// 整体变暗。
	ID2D1SolidColorBrush* dimBrush = nullptr;
	if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(
			D2D1::ColorF(0.0f, 0.0f, 0.0f, kDimOpacity), &dimBrush))) {
		renderTarget_->FillRectangle(full, dimBrush);
		dimBrush->Release();
	}

	const bool showSelection = hasSelection_ && core::isValidSelection(selection_);
	// M4 窗口点选：无选区空闲态悬停候选窗口——窗口内恢复原亮度 + 1px 亮蓝边框，
	// 不显示手柄、尺寸提示和工具条（单击选中后才走正常选区状态）。
	const bool showHover = !showSelection && mode_ == DragMode::None && hasHoverWindow_ &&
		core::isValidSelection(hoverWindow_);
	if (showHover) {
		const D2D1_RECT_F hover = toRectF(hoverWindow_);
		renderTarget_->PushAxisAlignedClip(hover, D2D1_ANTIALIAS_MODE_ALIASED);
		renderTarget_->DrawBitmap(bitmap_, full, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
		renderTarget_->PopAxisAlignedClip();
		ID2D1SolidColorBrush* borderBrush = nullptr;
		if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(kBorderColor, &borderBrush))) {
			renderTarget_->DrawRectangle(hover, borderBrush, kBorderWidth);
			borderBrush->Release();
		}
	}
	if (showSelection) {
		const D2D1_RECT_F sel = D2D1::RectF(
			static_cast<float>(selection_.left), static_cast<float>(selection_.top),
			static_cast<float>(selection_.right), static_cast<float>(selection_.bottom));

		// 选区内恢复原始亮度：裁剪到选区后把冻结原图再画一遍。
		renderTarget_->PushAxisAlignedClip(sel, D2D1_ANTIALIAS_MODE_ALIASED);
		renderTarget_->DrawBitmap(bitmap_, full, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
		{
			const core::ImageView source{
				static_cast<const unsigned char*>(capture_.pixels()),
				capture_.width(),
				capture_.height(),
				capture_.pitch()};
			std::vector<core::Annotation> drawList = annotations_.items();
			if (hasPreview_) {
				drawList.push_back(preview_);
			}
			drawAnnotations(renderTarget_, drawList, source);
		}
		renderTarget_->PopAxisAlignedClip();

		ID2D1SolidColorBrush* borderBrush = nullptr;
		if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(kBorderColor, &borderBrush))) {
			renderTarget_->DrawRectangle(sel, borderBrush, kBorderWidth);

			// 8 个手柄只在选区已落定（非拖拽中）时显示。
			if (mode_ == DragMode::None) {
				ID2D1SolidColorBrush* handleFill = nullptr;
				if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(kHandleFillColor, &handleFill))) {
					const float left = static_cast<float>(selection_.left);
					const float top = static_cast<float>(selection_.top);
					const float right = static_cast<float>(selection_.right);
					const float bottom = static_cast<float>(selection_.bottom);
					const float xs[3] = {left, (left + right) / 2.0f, right};
					const float ys[3] = {top, (top + bottom) / 2.0f, bottom};
					for (int ix = 0; ix < 3; ++ix) {
						for (int iy = 0; iy < 3; ++iy) {
							if (ix == 1 && iy == 1) {
								continue;  // 中间不是手柄
							}
							const float hx = xs[ix];
							const float hy = ys[iy];
							const D2D1_RECT_F handle = D2D1::RectF(
								hx - kHandleSize / 2.0f, hy - kHandleSize / 2.0f,
								hx + kHandleSize / 2.0f, hy + kHandleSize / 2.0f);
							renderTarget_->FillRectangle(handle, handleFill);
							renderTarget_->DrawRectangle(handle, borderBrush, kHandleOutlineWidth);
						}
					}
					handleFill->Release();
				}
			}
			borderBrush->Release();
		}

		// 尺寸提示：默认在选区左上角外侧；上面放不下时放进选区内部左上。
		if (ensureTextResources()) {
			wchar_t text[32]{};
			swprintf_s(text, L"%d × %d",
				selection_.right - selection_.left, selection_.bottom - selection_.top);
			const UINT32 length = static_cast<UINT32>(wcslen(text));

			IDWriteTextLayout* layout = nullptr;
			if (SUCCEEDED(writeFactory_->CreateTextLayout(
					text, length, textFormat_, screenWidth, screenHeight, &layout))) {
				DWRITE_TEXT_METRICS metrics{};
				if (SUCCEEDED(layout->GetMetrics(&metrics))) {
					const float boxWidth = metrics.widthIncludingTrailingWhitespace + kHintPaddingX * 2.0f;
					const float boxHeight = metrics.height + kHintPaddingY * 2.0f;
					float boxX = static_cast<float>(selection_.left);
					float boxY = static_cast<float>(selection_.top) - boxHeight - kHintGap;
					if (boxY < 0.0f) {
						boxX = static_cast<float>(selection_.left) + kHintGap;
						boxY = static_cast<float>(selection_.top) + kHintGap;
					}
					if (boxX + boxWidth > screenWidth) {
						boxX = screenWidth - boxWidth;
					}
					if (boxX < 0.0f) {
						boxX = 0.0f;
					}
					if (boxY + boxHeight > screenHeight) {
						boxY = screenHeight - boxHeight;
					}
					if (boxY < 0.0f) {
						boxY = 0.0f;
					}

					const D2D1_RECT_F box = D2D1::RectF(boxX, boxY, boxX + boxWidth, boxY + boxHeight);
					// 选区落定后用白底圆角框黑字；拖拽/移动/调整过程中保持深色底白字。
					const bool settled = (mode_ == DragMode::None);
					const D2D1_COLOR_F backgroundColor =
						settled ? kHintSettledBackgroundColor : kHintBackgroundColor;
					const D2D1_COLOR_F textColor = settled ? kHintSettledTextColor : kHintTextColor;
					ID2D1SolidColorBrush* backgroundBrush = nullptr;
					if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(backgroundColor, &backgroundBrush))) {
						if (settled) {
							renderTarget_->FillRoundedRectangle(
								D2D1::RoundedRect(box, kHintCornerRadius, kHintCornerRadius), backgroundBrush);
						} else {
							renderTarget_->FillRectangle(box, backgroundBrush);
						}
						backgroundBrush->Release();
					}
					ID2D1SolidColorBrush* textBrush = nullptr;
					if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(textColor, &textBrush))) {
						const D2D1_RECT_F textRect = D2D1::RectF(
							boxX + kHintPaddingX, boxY + kHintPaddingY,
							boxX + boxWidth - kHintPaddingX, boxY + boxHeight - kHintPaddingY);
						renderTarget_->DrawText(text, length, textFormat_, textRect, textBrush);
						textBrush->Release();
					}
				}
				layout->Release();
			}
		}

		// V4 工具条：只在选区落定（非拖拽中）时显示。
		if (mode_ == DragMode::None) {
			const ToolbarGeometry g = computeToolbar(selection_, capture_.width(), capture_.height());
			ID2D1SolidColorBrush* barBrush = nullptr;
			if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(kToolbarBackgroundColor, &barBrush))) {
				renderTarget_->FillRoundedRectangle(
					D2D1::RoundedRect(toRectF(g.bar), kToolbarCornerRadius, kToolbarCornerRadius), barBrush);
				barBrush->Release();
			}

			// 激活工具的底色。
			if (activeTool_ != ToolbarAction::None) {
				const core::Rect* activeRect = toolbarButtonRect(g, activeTool_);
				if (activeRect != nullptr) {
					ID2D1SolidColorBrush* activeBrush = nullptr;
					if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(kToolbarActiveColor, &activeBrush))) {
						renderTarget_->FillRoundedRectangle(
							D2D1::RoundedRect(
								toRectF(*activeRect), kToolbarButtonCornerRadius, kToolbarButtonCornerRadius),
							activeBrush);
						activeBrush->Release();
					}
				}
			}

			// 按钮悬停高亮（无可撤标注时撤销按钮不点亮、不响应）。
			if (hovered_ != ToolbarAction::None && hovered_ != activeTool_) {
				const core::Rect* hoverRect = toolbarButtonRect(g, hovered_);
				if (hoverRect != nullptr) {
					ID2D1SolidColorBrush* hoverBrush = nullptr;
					if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(kToolbarHoverColor, &hoverBrush))) {
						renderTarget_->FillRoundedRectangle(
							D2D1::RoundedRect(
								toRectF(*hoverRect), kToolbarButtonCornerRadius, kToolbarButtonCornerRadius),
							hoverBrush);
						hoverBrush->Release();
					}
				}
			}

			// 三条分隔线：清空/退出 | 六工具 | 撤销/颜色 | 保存/复制。
			ID2D1SolidColorBrush* separatorBrush = nullptr;
			if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(kToolbarSeparatorColor, &separatorBrush))) {
				for (int i = 0; i < kToolbarGroupCount - 1; ++i) {
					renderTarget_->DrawLine(
						D2D1::Point2F(g.separatorX[i], static_cast<float>(g.bar.top) + 8.0f),
						D2D1::Point2F(g.separatorX[i], static_cast<float>(g.bar.bottom) - 8.0f),
						separatorBrush, static_cast<float>(kToolbarSeparatorWidth));
				}
				separatorBrush->Release();
			}

			// 图标：复制 = 绿色勾；保存 = 白色向下箭头进托盘。
			ID2D1SolidColorBrush* copyBrush = nullptr;
			if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(kCopyIconColor, &copyBrush))) {
				drawCopyIcon(renderTarget_, toRectF(g.copyButton), copyBrush);
				copyBrush->Release();
			}
			ID2D1SolidColorBrush* saveBrush = nullptr;
			if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(kSaveIconColor, &saveBrush))) {
				drawSaveIcon(renderTarget_, toRectF(g.saveButton), saveBrush);
				saveBrush->Release();
			}

			// 六个工具 + 当前色色块。
			ID2D1SolidColorBrush* toolBrush = nullptr;
			if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(kToolIconColor, &toolBrush))) {
				drawRectangleIcon(renderTarget_, toRectF(g.rectButton), toolBrush);
				drawEllipseIcon(renderTarget_, toRectF(g.ellipseButton), toolBrush);
				drawArrowIcon(renderTarget_, toRectF(g.arrowButton), toolBrush);
				drawBrushIcon(renderTarget_, toRectF(g.brushButton), toolBrush);
				drawTextIcon(renderTarget_, toRectF(g.textButton), toolBrush);
				drawMosaicIcon(renderTarget_, toRectF(g.mosaicButton), toolBrush);
				toolBrush->Release();
			}
			// 撤销：没有可撤标注时置灰。
			ID2D1SolidColorBrush* undoBrush = nullptr;
			if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(
					annotations_.empty() ? kDisabledIconColor : kToolIconColor, &undoBrush))) {
				drawUndoIcon(renderTarget_, toRectF(g.undoButton), undoBrush);
				undoBrush->Release();
			}
			// 录像：占位，固定置灰、不响应。
			ID2D1SolidColorBrush* recordBrush = nullptr;
			if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(kDisabledIconColor, &recordBrush))) {
				drawRecordIcon(renderTarget_, toRectF(g.recordButton), recordBrush);
				recordBrush->Release();
			}
			ID2D1SolidColorBrush* colorFill = nullptr;
			if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(toD2DColor(currentColor_), &colorFill))) {
				ID2D1SolidColorBrush* colorBorder = nullptr;
				if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(kColorSwatchBorderColor, &colorBorder))) {
					drawColorSwatch(renderTarget_, toRectF(g.colorButton), colorFill, colorBorder);
					colorBorder->Release();
				}
				colorFill->Release();
			}
			ID2D1SolidColorBrush* trashBrush = nullptr;
			if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(
					annotations_.empty() ? kDisabledIconColor : kTrashIconColor, &trashBrush))) {
				drawTrashIcon(renderTarget_, toRectF(g.trashButton), trashBrush);
				trashBrush->Release();
			}
			ID2D1SolidColorBrush* closeBrush = nullptr;
			if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(kCloseIconColor, &closeBrush))) {
				drawCloseIcon(renderTarget_, toRectF(g.closeButton), closeBrush);
				closeBrush->Release();
			}
			// 调色板弹条（展开时）。
			if (paletteOpen_) {
				const PaletteGeometry pal =
					computePalette(g, g.colorButton, capture_.width(), capture_.height());
				drawPalettePopup(renderTarget_, pal, currentColor_);
			}
		}
	}

	const HRESULT hr = renderTarget_->EndDraw();
	if (hr == D2DERR_RECREATE_TARGET) {
		// 设备丢失：丢掉设备和位图，下一次 WM_PAINT 用保留的像素重新创建。
		releaseBitmap();
		releaseRenderTarget();
		InvalidateRect(hwnd_, nullptr, FALSE);
	}
}

bool Overlay::ensureRenderTarget()
{
	if (renderTarget_ != nullptr) {
		return true;
	}
	if (factory_ == nullptr) {
		if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &factory_))) {
			return false;
		}
	}
	const int width = GetSystemMetrics(SM_CXSCREEN);
	const int height = GetSystemMetrics(SM_CYSCREEN);
	if (width <= 0 || height <= 0) {
		return false;
	}
	// dpi 固定 96：1 DIP = 1 物理像素，绘制坐标与抓屏位图 1:1（U6）。
	const D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
		D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(), 96.0f, 96.0f);
	const D2D1_HWND_RENDER_TARGET_PROPERTIES hwndProps = D2D1::HwndRenderTargetProperties(
		hwnd_, D2D1::SizeU(static_cast<UINT32>(width), static_cast<UINT32>(height)));
	if (FAILED(factory_->CreateHwndRenderTarget(props, hwndProps, &renderTarget_))) {
		renderTarget_ = nullptr;
		return false;
	}
	return true;
}

bool Overlay::ensureTextResources()
{
	if (textFormat_ != nullptr) {
		return true;
	}
	if (writeFactory_ == nullptr) {
		if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
				reinterpret_cast<IUnknown**>(&writeFactory_)))) {
			writeFactory_ = nullptr;
			return false;
		}
	}
	if (FAILED(writeFactory_->CreateTextFormat(
			L"Segoe UI", nullptr,
			DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
			kHintFontSize, L"en-US", &textFormat_))) {
		textFormat_ = nullptr;
		return false;
	}
	textFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
	textFormat_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
	return true;
}

bool Overlay::createBitmapFromCapture()
{
	if (renderTarget_ == nullptr || !capture_.valid()) {
		return false;
	}
	const D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
		D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96.0f, 96.0f);
	const HRESULT hr = renderTarget_->CreateBitmap(
		D2D1::SizeU(static_cast<UINT32>(capture_.width()), static_cast<UINT32>(capture_.height())),
		capture_.pixels(), capture_.pitch(), props, &bitmap_);
	if (FAILED(hr)) {
		bitmap_ = nullptr;
		return false;
	}
	return true;
}

void Overlay::releaseBitmap()
{
	if (bitmap_ != nullptr) {
		bitmap_->Release();
		bitmap_ = nullptr;
	}
}

void Overlay::releaseRenderTarget()
{
	if (renderTarget_ != nullptr) {
		renderTarget_->Release();
		renderTarget_ = nullptr;
	}
}

}  // namespace shotmark::platform::win32
