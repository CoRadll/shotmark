#include "shotmark/platform/win32/overlay.hpp"

#include <d2d1.h>
#include <d2d1helper.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cwchar>

#include "shotmark/platform/win32/annotationRenderer.hpp"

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

// ---- 工具条（V4，U9）：视觉与布局参数 ----
constexpr int kToolbarHeight = 36;
constexpr int kToolbarPaddingX = 6;
constexpr int kToolbarButtonSize = 28;
constexpr int kToolbarButtonGap = 2;
constexpr int kToolbarSeparatorMargin = 5;
constexpr int kToolbarSeparatorWidth = 1;
constexpr int kToolbarReservedWidth = 156;  // 给 M3 标注按钮预留的空间
constexpr int kToolbarGap = 8;              // 工具条与选区底边的间隔
constexpr int kToolbarWidth =
	kToolbarPaddingX * 2 + kToolbarButtonSize * 2 + kToolbarButtonGap +
	kToolbarSeparatorMargin * 2 + kToolbarSeparatorWidth + kToolbarReservedWidth;
constexpr float kToolbarCornerRadius = 6.0f;
constexpr float kToolbarButtonCornerRadius = 4.0f;
constexpr float kIconStrokeWidth = 2.2f;

const D2D1_COLOR_F kToolbarBackgroundColor = D2D1::ColorF(0x1F1F1F, 0.95f);
const D2D1_COLOR_F kToolbarHoverColor = D2D1::ColorF(0x3A3A3A, 1.0f);
const D2D1_COLOR_F kToolbarSeparatorColor = D2D1::ColorF(0x555555);
const D2D1_COLOR_F kCopyIconColor = D2D1::ColorF(0x34C759);
const D2D1_COLOR_F kSaveIconColor = D2D1::ColorF(0xFFFFFF);

struct ToolbarGeometry {
	core::Rect bar;
	core::Rect copyButton;
	core::Rect saveButton;
};

bool rectContains(const core::Rect& r, core::Point p)
{
	return p.x >= r.left && p.x < r.right && p.y >= r.top && p.y < r.bottom;
}

// U9 定位：右端对齐选区右边缘向左延伸，越左顶到屏幕左边；默认在选区下方，越下顶到屏幕下边。
ToolbarGeometry computeToolbar(const core::Rect& selection, int screenWidth, int screenHeight)
{
	const int maxBarX = std::max(0, screenWidth - kToolbarWidth);
	const int barX = std::clamp(selection.right - kToolbarWidth, 0, maxBarX);
	const int maxBarY = std::max(0, screenHeight - kToolbarHeight);
	const int barY = std::clamp(selection.bottom + kToolbarGap, 0, maxBarY);
	const int buttonY = barY + (kToolbarHeight - kToolbarButtonSize) / 2;
	// 图标从右向左排：最右是复制，往左依次是保存、分隔线、标注预留区。
	const int copyX = barX + kToolbarWidth - kToolbarPaddingX - kToolbarButtonSize;
	const int saveX = copyX - kToolbarButtonGap - kToolbarButtonSize;
	return ToolbarGeometry{
		core::Rect{barX, barY, barX + kToolbarWidth, barY + kToolbarHeight},
		core::Rect{copyX, buttonY, copyX + kToolbarButtonSize, buttonY + kToolbarButtonSize},
		core::Rect{saveX, buttonY, saveX + kToolbarButtonSize, buttonY + kToolbarButtonSize},
	};
}

D2D1_RECT_F toRectF(const core::Rect& r)
{
	return D2D1::RectF(
		static_cast<float>(r.left), static_cast<float>(r.top),
		static_cast<float>(r.right), static_cast<float>(r.bottom));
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
	releaseBitmap();
	capture_.release();
	resetInteraction();
	annotations_.clear();
}

void Overlay::resetInteraction()
{
	mode_ = DragMode::None;
	hasSelection_ = false;
	selection_ = {};
	dragStart_ = {};
	dragOrigin_ = {};
	handle_ = core::HitTarget::None;
	hovered_ = ToolbarAction::None;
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
		selection_ = core::moveSelection(dragOrigin_, dx, dy, screenWidth, screenHeight);
		hasSelection_ = true;
		break;
	}
	case DragMode::Resizing:
		selection_ = core::resizeSelection(dragOrigin_, handle_, p, screenWidth, screenHeight);
		hasSelection_ = true;
		break;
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

ToolbarAction Overlay::onMouseDown(core::Point p)
{
	if (!capture_.valid() || mode_ != DragMode::None) {
		return ToolbarAction::None;
	}
	if (hasSelection_) {
		if (pointInToolbar(p)) {
			// 点在工具条上：按钮返回动作，其余空白（含预留区）吞掉不处理。
			hovered_ = toolbarButtonAt(p);
			return hovered_;
		}
		const core::HitTarget target = core::hitTestSelection(selection_, p, kHandleHitTolerance);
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
		// 点空白：丢弃旧选区，以该点为起点重新框选。
	}
	mode_ = DragMode::Selecting;
	dragStart_ = p;
	hasSelection_ = false;
	selection_ = {};
	handle_ = core::HitTarget::None;
	hovered_ = ToolbarAction::None;
	return ToolbarAction::None;
}

bool Overlay::onMouseMove(core::Point p)
{
	if (mode_ != DragMode::None) {
		updateSelection(p);
		return true;
	}
	const ToolbarAction hovered = toolbarButtonAt(p);
	if (hovered != hovered_) {
		hovered_ = hovered;
		return true;
	}
	return false;
}

void Overlay::onMouseUp(core::Point p)
{
	if (mode_ == DragMode::None) {
		return;
	}
	updateSelection(p);
	if (mode_ == DragMode::Selecting && !core::isValidSelection(selection_)) {
		// 松开时仍小于 3×3：视为点击，不留下选区。
		hasSelection_ = false;
		selection_ = {};
	} else {
		hasSelection_ = true;
	}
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
	if (hasSelection_) {
		if (pointInToolbar(p)) {
			return LoadCursorW(
				nullptr, toolbarButtonAt(p) != ToolbarAction::None ? IDC_HAND : IDC_ARROW);
		}
		return cursorForTarget(core::hitTestSelection(selection_, p, kHandleHitTolerance));
	}
	return cursorForTarget(core::HitTarget::None);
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
			drawAnnotations(renderTarget_, annotations_.items(), source);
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

			// 按钮悬停高亮。
			if (hovered_ != ToolbarAction::None) {
				const core::Rect& buttonRect = (hovered_ == ToolbarAction::Copy) ? g.copyButton : g.saveButton;
				ID2D1SolidColorBrush* hoverBrush = nullptr;
				if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(kToolbarHoverColor, &hoverBrush))) {
					renderTarget_->FillRoundedRectangle(
						D2D1::RoundedRect(
							toRectF(buttonRect), kToolbarButtonCornerRadius, kToolbarButtonCornerRadius),
						hoverBrush);
					hoverBrush->Release();
				}
			}

			// 分隔线 + 右侧标注预留区（当前留空）。
			const float separatorX = static_cast<float>(g.saveButton.left - kToolbarSeparatorMargin) -
				static_cast<float>(kToolbarSeparatorWidth) / 2.0f;
			ID2D1SolidColorBrush* separatorBrush = nullptr;
			if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(kToolbarSeparatorColor, &separatorBrush))) {
				renderTarget_->DrawLine(
					D2D1::Point2F(separatorX, static_cast<float>(g.bar.top) + 8.0f),
					D2D1::Point2F(separatorX, static_cast<float>(g.bar.bottom) - 8.0f),
					separatorBrush, static_cast<float>(kToolbarSeparatorWidth));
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
