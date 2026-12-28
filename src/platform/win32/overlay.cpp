#include "shotmark/platform/win32/overlay.hpp"

#include <d2d1.h>
#include <d2d1helper.h>

namespace shotmark::platform::win32 {
namespace {

// 全体变暗的半透明黑遮罩的透明度（U2）。
constexpr float kDimOpacity = 0.45f;

}  // namespace

Overlay::~Overlay()
{
	releaseBitmap();
	releaseRenderTarget();
	if (factory_ != nullptr) {
		factory_->Release();
		factory_ = nullptr;
	}
}

bool Overlay::capture(HWND hwnd)
{
	hwnd_ = hwnd;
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

	renderTarget_->BeginDraw();
	renderTarget_->SetTransform(D2D1::Matrix3x2F::Identity());

	const D2D1_RECT_F rect = D2D1::RectF(
		0.0f, 0.0f,
		static_cast<float>(capture_.width()), static_cast<float>(capture_.height()));
	renderTarget_->DrawBitmap(bitmap_, rect, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);

	ID2D1SolidColorBrush* dimBrush = nullptr;
	if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(
			D2D1::ColorF(0.0f, 0.0f, 0.0f, kDimOpacity), &dimBrush))) {
		renderTarget_->FillRectangle(rect, dimBrush);
		dimBrush->Release();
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
