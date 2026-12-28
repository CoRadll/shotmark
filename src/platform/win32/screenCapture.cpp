#include "shotmark/platform/win32/screenCapture.hpp"

#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

#include <cstring>
#include <utility>
#include <vector>

namespace shotmark::platform::win32 {
namespace {

using Microsoft::WRL::ComPtr;

// AcquireNextFrame 的等待上限：游戏/视频等高帧率画面很快有帧；
// 静态桌面没有更新时会在超时后交给 GDI 回退。
constexpr UINT kAcquireTimeoutMs = 100;

}  // namespace

bool ScreenCapture::capture()
{
	release();
	if (captureWithDxgi()) {
		return true;
	}
	return captureWithGdi();
}

void ScreenCapture::release()
{
	pixels_.clear();
	pixels_.shrink_to_fit();
	width_ = 0;
	height_ = 0;
}

bool ScreenCapture::captureWithDxgi()
{
	// 找主屏：桌面坐标包含 (0,0) 的那个 output（只支持单屏）。
	ComPtr<IDXGIFactory1> factory;
	if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf())))) {
		return false;
	}
	ComPtr<IDXGIAdapter1> chosenAdapter;
	ComPtr<IDXGIOutput1> chosenOutput;
	for (UINT ai = 0;; ++ai) {
		ComPtr<IDXGIAdapter1> adapter;
		if (factory->EnumAdapters1(ai, adapter.GetAddressOf()) == DXGI_ERROR_NOT_FOUND) {
			break;
		}
		for (UINT oi = 0;; ++oi) {
			ComPtr<IDXGIOutput> output;
			if (adapter->EnumOutputs(oi, output.GetAddressOf()) == DXGI_ERROR_NOT_FOUND) {
				break;
			}
			DXGI_OUTPUT_DESC desc{};
			if (FAILED(output->GetDesc(&desc))) {
				continue;
			}
			if (desc.AttachedToDesktop &&
				desc.DesktopCoordinates.left <= 0 && desc.DesktopCoordinates.right > 0 &&
				desc.DesktopCoordinates.top <= 0 && desc.DesktopCoordinates.bottom > 0) {
				chosenAdapter = adapter;
				output.As(&chosenOutput);
				break;
			}
		}
		if (chosenOutput.Get() != nullptr) {
			break;
		}
	}
	if (chosenAdapter.Get() == nullptr || chosenOutput.Get() == nullptr) {
		return false;
	}

	// 在驱动该 output 的适配器上建 D3D11 设备。
	ComPtr<ID3D11Device> device;
	ComPtr<ID3D11DeviceContext> context;
	const D3D_FEATURE_LEVEL levels[] = {
		D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
	const HRESULT deviceHr = D3D11CreateDevice(
		chosenAdapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
		levels, static_cast<UINT>(_countof(levels)), D3D11_SDK_VERSION,
		device.GetAddressOf(), nullptr, context.GetAddressOf());
	if (FAILED(deviceHr) || device.Get() == nullptr || context.Get() == nullptr) {
		return false;
	}

	ComPtr<IDXGIOutputDuplication> duplication;
	if (FAILED(chosenOutput->DuplicateOutput(device.Get(), duplication.GetAddressOf()))) {
		return false;
	}

	// 取“桌面图像有更新”的帧。AcquireNextFrame 第一次返回的常常是仅指针变化
	// （LastPresentTime == 0 / AccumulatedFrames == 0）的帧，它的纹理实测是全黑的；
	// 跳过这种帧继续取，直到拿到真正的桌面帧或超时（超时由调用方回退 GDI）。
	DXGI_OUTDUPL_FRAME_INFO frameInfo{};
	ComPtr<IDXGIResource> desktopResource;
	bool gotDesktopFrame = false;
	const ULONGLONG deadline = GetTickCount64() + kAcquireTimeoutMs;
	for (;;) {
		const ULONGLONG now = GetTickCount64();
		const UINT remaining = (now >= deadline) ? 0 : static_cast<UINT>(deadline - now);
		frameInfo = {};
		desktopResource.Reset();
		const HRESULT acquireHr = duplication->AcquireNextFrame(
			remaining, &frameInfo, desktopResource.GetAddressOf());
		if (acquireHr == DXGI_ERROR_WAIT_TIMEOUT) {
			break;
		}
		if (FAILED(acquireHr) || desktopResource.Get() == nullptr) {
			return false;
		}
		if (frameInfo.LastPresentTime.QuadPart != 0) {
			gotDesktopFrame = true;
			break;
		}
		// 仅指针更新：释放后继续等下一帧。
		duplication->ReleaseFrame();
		if (GetTickCount64() >= deadline) {
			break;
		}
	}
	if (!gotDesktopFrame) {
		return false;
	}

	ComPtr<ID3D11Texture2D> texture;
	HRESULT hr = desktopResource.As(&texture);
	if (FAILED(hr) || texture.Get() == nullptr) {
		duplication->ReleaseFrame();
		return false;
	}

	D3D11_TEXTURE2D_DESC desc{};
	texture->GetDesc(&desc);
	if (desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM || desc.Width == 0 || desc.Height == 0) {
		// 只处理标准 SDR 的 32 位 BGRA；其它格式（如 HDR）退回 GDI。
		duplication->ReleaseFrame();
		return false;
	}

	// 拷到 CPU 可读的 staging texture，再逐行读回（RowPitch 可能大于一行像素宽度）。
	D3D11_TEXTURE2D_DESC stagingDesc = desc;
	stagingDesc.Usage = D3D11_USAGE_STAGING;
	stagingDesc.BindFlags = 0;
	stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	stagingDesc.MiscFlags = 0;
	ComPtr<ID3D11Texture2D> staging;
	hr = device->CreateTexture2D(&stagingDesc, nullptr, staging.GetAddressOf());
	if (FAILED(hr) || staging.Get() == nullptr) {
		duplication->ReleaseFrame();
		return false;
	}
	context->CopyResource(staging.Get(), texture.Get());

	D3D11_MAPPED_SUBRESOURCE mapped{};
	hr = context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped);
	if (FAILED(hr) || mapped.pData == nullptr) {
		duplication->ReleaseFrame();
		return false;
	}

	const UINT width = desc.Width;
	const UINT height = desc.Height;
	std::vector<unsigned char> buffer(static_cast<size_t>(width) * height * 4);
	const unsigned char* source = static_cast<const unsigned char*>(mapped.pData);
	for (UINT y = 0; y < height; ++y) {
		std::memcpy(
			buffer.data() + static_cast<size_t>(y) * width * 4,
			source + static_cast<size_t>(y) * mapped.RowPitch,
			static_cast<size_t>(width) * 4);
	}
	context->Unmap(staging.Get(), 0);
	duplication->ReleaseFrame();

	pixels_ = std::move(buffer);
	width_ = static_cast<int>(width);
	height_ = static_cast<int>(height);
	return true;
}

bool ScreenCapture::captureWithGdi()
{
	// DPI 感知为 Per-Monitor V2（U6）时这里拿到的是主屏的物理像素尺寸。
	const int width = GetSystemMetrics(SM_CXSCREEN);
	const int height = GetSystemMetrics(SM_CYSCREEN);
	if (width <= 0 || height <= 0) {
		return false;
	}

	HDC screenDc = GetDC(nullptr);
	if (screenDc == nullptr) {
		return false;
	}
	HDC memoryDc = CreateCompatibleDC(screenDc);
	if (memoryDc == nullptr) {
		ReleaseDC(nullptr, screenDc);
		return false;
	}

	BITMAPINFO info{};
	info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	info.bmiHeader.biWidth = width;
	info.bmiHeader.biHeight = -height;  // 负高度 = top-down，像素顺序与 D2D 位图一致
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	info.bmiHeader.biCompression = BI_RGB;

	void* bits = nullptr;
	HBITMAP bitmap = CreateDIBSection(memoryDc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
	if (bitmap == nullptr || bits == nullptr) {
		if (bitmap != nullptr) {
			DeleteObject(bitmap);
		}
		DeleteDC(memoryDc);
		ReleaseDC(nullptr, screenDc);
		return false;
	}

	HGDIOBJ oldBitmap = SelectObject(memoryDc, bitmap);
	const BOOL copied = BitBlt(memoryDc, 0, 0, width, height, screenDc, 0, 0, SRCCOPY);
	ReleaseDC(nullptr, screenDc);

	bool ok = false;
	if (copied) {
		std::vector<unsigned char> buffer(static_cast<size_t>(width) * height * 4);
		std::memcpy(buffer.data(), bits, buffer.size());
		pixels_ = std::move(buffer);
		width_ = width;
		height_ = height;
		ok = true;
	}

	SelectObject(memoryDc, oldBitmap);
	DeleteObject(bitmap);
	DeleteDC(memoryDc);
	return ok;
}

}  // namespace shotmark::platform::win32
