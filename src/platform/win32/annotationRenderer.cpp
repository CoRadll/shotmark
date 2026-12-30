#include "shotmark/platform/win32/annotationRenderer.hpp"

#include <d2d1.h>
#include <d2d1helper.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "shotmark/core/arrow.hpp"
#include "shotmark/core/mosaic.hpp"
#include "shotmark/core/selection.hpp"

namespace shotmark::platform::win32 {
namespace {

using Microsoft::WRL::ComPtr;

D2D1_COLOR_F toD2DColor(core::Color color)
{
	return D2D1::ColorF(
		static_cast<float>((color >> 16) & 0xFFu) / 255.0f,
		static_cast<float>((color >> 8) & 0xFFu) / 255.0f,
		static_cast<float>(color & 0xFFu) / 255.0f,
		static_cast<float>((color >> 24) & 0xFFu) / 255.0f);
}

D2D1_RECT_F toRectF(const core::Rect& r)
{
	return D2D1::RectF(
		static_cast<float>(r.left), static_cast<float>(r.top),
		static_cast<float>(r.right), static_cast<float>(r.bottom));
}

D2D1_POINT_2F toPointF(const core::Point& p)
{
	return D2D1::Point2F(static_cast<float>(p.x), static_cast<float>(p.y));
}

ComPtr<ID2D1SolidColorBrush> createBrush(ID2D1RenderTarget* target, core::Color color)
{
	ComPtr<ID2D1SolidColorBrush> brush;
	if (FAILED(target->CreateSolidColorBrush(toD2DColor(color), brush.GetAddressOf()))) {
		brush.Reset();
	}
	return brush;
}

// 箭头头部：以箭尖为顶点、两翼为底边的实心三角形。
void drawArrowHead(
	ID2D1RenderTarget* target,
	ID2D1Factory* factory,
	const core::Annotation& a,
	ID2D1Brush* brush)
{
	if (factory == nullptr) {
		return;
	}
	const std::vector<core::Point> wings =
		core::arrowHeadPoints(a.tip, a.tail, kArrowHeadLength, kArrowHeadWidth);
	if (wings.size() != 2) {
		return;
	}
	ComPtr<ID2D1PathGeometry> geometry;
	if (FAILED(factory->CreatePathGeometry(geometry.GetAddressOf()))) {
		return;
	}
	ComPtr<ID2D1GeometrySink> sink;
	if (FAILED(geometry->Open(sink.GetAddressOf()))) {
		return;
	}
	sink->BeginFigure(toPointF(a.tip), D2D1_FIGURE_BEGIN_FILLED);
	sink->AddLine(toPointF(wings[0]));
	sink->AddLine(toPointF(wings[1]));
	sink->EndFigure(D2D1_FIGURE_END_CLOSED);
	if (SUCCEEDED(sink->Close())) {
		target->FillGeometry(geometry.Get(), brush);
	}
}

// 马赛克：从冻结原图裁出该区域 → 对副本像素化 → 作为位图画回该区域。
// 块网格以标注自身 rect 的左上角为基准，选区裁剪交给调用方。
void drawMosaic(ID2D1RenderTarget* target, const core::Annotation& a, const core::ImageView& source)
{
	if (a.rect.right <= a.rect.left || a.rect.bottom <= a.rect.top) {
		return;
	}
	if (a.rect.left < 0 || a.rect.top < 0 || a.rect.right > source.width || a.rect.bottom > source.height) {
		return;
	}
	core::CroppedImage tile = core::cropSelection(source, a.rect);
	if (tile.width <= 0 || tile.height <= 0) {
		return;
	}
	core::pixelateRegion(tile, core::Rect{0, 0, tile.width, tile.height}, kMosaicBlockSize);

	const D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
		D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96.0f, 96.0f);
	ComPtr<ID2D1Bitmap> bitmap;
	const HRESULT hr = target->CreateBitmap(
		D2D1::SizeU(static_cast<UINT32>(tile.width), static_cast<UINT32>(tile.height)),
		tile.pixels.data(), static_cast<UINT32>(tile.width) * 4u, props, bitmap.GetAddressOf());
	if (FAILED(hr)) {
		return;
	}
	target->DrawBitmap(
		bitmap.Get(), toRectF(a.rect), 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
}

}  // namespace

void drawAnnotations(
	ID2D1RenderTarget* target,
	const std::vector<core::Annotation>& annotations,
	const core::ImageView& source)
{
	if (target == nullptr || annotations.empty()) {
		return;
	}

	ID2D1Factory* factory = nullptr;
	target->GetFactory(&factory);

	// 圆头圆角描边：箭头杆、画笔更自然；矩形/椭圆用默认直角也行，统一一套即可。
	ComPtr<ID2D1StrokeStyle> roundStroke;
	if (factory != nullptr) {
		const D2D1_STROKE_STYLE_PROPERTIES strokeProps = D2D1::StrokeStyleProperties(
			D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
		factory->CreateStrokeStyle(&strokeProps, nullptr, 0, roundStroke.GetAddressOf());
	}

	// 文字资源：只有存在文字标注时才创建，失败时其余标注照常画。
	ComPtr<IDWriteFactory> writeFactory;
	ComPtr<IDWriteTextFormat> textFormat;
	bool hasText = false;
	for (const core::Annotation& a : annotations) {
		if (a.kind == core::AnnotationKind::Text && !a.text.empty()) {
			hasText = true;
			break;
		}
	}
	if (hasText) {
		const HRESULT hr = DWriteCreateFactory(
			DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
			reinterpret_cast<IUnknown**>(writeFactory.GetAddressOf()));
		if (SUCCEEDED(hr) && writeFactory != nullptr) {
			if (FAILED(writeFactory->CreateTextFormat(
					L"Microsoft YaHei", nullptr,
					DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
					kAnnotationFontSize, L"zh-CN", textFormat.GetAddressOf()))) {
				textFormat.Reset();
			} else {
				textFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
				textFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
				textFormat->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
			}
		}
	}

	for (const core::Annotation& a : annotations) {
		switch (a.kind) {
		case core::AnnotationKind::Rectangle: {
			const ComPtr<ID2D1SolidColorBrush> brush = createBrush(target, a.color);
			if (brush != nullptr) {
				target->DrawRectangle(toRectF(a.rect), brush.Get(), kAnnotationStrokeWidth, roundStroke.Get());
			}
			break;
		}
		case core::AnnotationKind::Ellipse: {
			const ComPtr<ID2D1SolidColorBrush> brush = createBrush(target, a.color);
			if (brush != nullptr) {
				const float cx = (static_cast<float>(a.rect.left) + static_cast<float>(a.rect.right)) / 2.0f;
				const float cy = (static_cast<float>(a.rect.top) + static_cast<float>(a.rect.bottom)) / 2.0f;
				const float rx = static_cast<float>(a.rect.right - a.rect.left) / 2.0f;
				const float ry = static_cast<float>(a.rect.bottom - a.rect.top) / 2.0f;
				target->DrawEllipse(
					D2D1::Ellipse(D2D1::Point2F(cx, cy), rx, ry),
					brush.Get(), kAnnotationStrokeWidth, roundStroke.Get());
			}
			break;
		}
		case core::AnnotationKind::Arrow: {
			const ComPtr<ID2D1SolidColorBrush> brush = createBrush(target, a.color);
			if (brush != nullptr) {
				target->DrawLine(
					toPointF(a.tail), toPointF(a.tip), brush.Get(), kAnnotationStrokeWidth, roundStroke.Get());
				drawArrowHead(target, factory, a, brush.Get());
			}
			break;
		}
		case core::AnnotationKind::Brush: {
			const ComPtr<ID2D1SolidColorBrush> brush = createBrush(target, a.color);
			if (brush == nullptr || a.points.empty()) {
				break;
			}
			if (a.points.size() == 1) {
				const float radius = kAnnotationStrokeWidth / 2.0f;
				target->FillEllipse(D2D1::Ellipse(toPointF(a.points[0]), radius, radius), brush.Get());
				break;
			}
			for (std::size_t i = 1; i < a.points.size(); ++i) {
				target->DrawLine(
					toPointF(a.points[i - 1]), toPointF(a.points[i]),
					brush.Get(), kAnnotationStrokeWidth, roundStroke.Get());
			}
			break;
		}
		case core::AnnotationKind::Text: {
			if (a.text.empty() || textFormat == nullptr) {
				break;
			}
			if (a.anchor.x < 0 || a.anchor.y < 0 ||
				a.anchor.x >= source.width || a.anchor.y >= source.height) {
				break;
			}
			const ComPtr<ID2D1SolidColorBrush> brush = createBrush(target, a.color);
			if (brush == nullptr) {
				break;
			}
			const D2D1_RECT_F rect = D2D1::RectF(
				static_cast<float>(a.anchor.x), static_cast<float>(a.anchor.y),
				static_cast<float>(source.width), static_cast<float>(source.height));
			target->DrawText(
				a.text.c_str(), static_cast<UINT32>(a.text.size()), textFormat.Get(),
				rect, brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
			break;
		}
		case core::AnnotationKind::Mosaic:
			drawMosaic(target, a, source);
			break;
		}
	}
}

}  // namespace shotmark::platform::win32
