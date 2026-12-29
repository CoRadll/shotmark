#include "shotmark/platform/win32/pngEncoder.hpp"

#include <wincodec.h>
#include <wrl/client.h>

#include <cwchar>
#include <vector>

namespace shotmark::platform::win32 {
namespace {

using Microsoft::WRL::ComPtr;

std::wstring formatHr(const wchar_t* what, HRESULT hr)
{
	wchar_t code[16]{};
	swprintf_s(code, L"%08X", static_cast<unsigned int>(hr));
	return std::wstring(what) + L"（HRESULT 0x" + code + L"）";
}

}  // namespace

bool savePng(const std::wstring& path, const core::CroppedImage& image, std::wstring& error)
{
	if (path.empty() || image.width <= 0 || image.height <= 0 ||
		image.pixels.size() < static_cast<std::size_t>(image.width) *
			static_cast<std::size_t>(image.height) * 4u) {
		error = L"保存失败：图像数据为空。";
		return false;
	}

	// PNG 用于截图结果，不需要透明：统一把 alpha 写成 255（GDI 回退抓到的 alpha 可能不是 255）。
	std::vector<unsigned char> pixels = image.pixels;
	for (std::size_t i = 3; i < pixels.size(); i += 4) {
		pixels[i] = 0xFF;
	}

	const UINT width = static_cast<UINT>(image.width);
	const UINT height = static_cast<UINT>(image.height);

	ComPtr<IWICImagingFactory> factory;
	HRESULT hr = CoCreateInstance(
		CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
		IID_PPV_ARGS(factory.GetAddressOf()));
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：无法创建 WIC 工厂", hr);
		return false;
	}

	ComPtr<IWICBitmap> bitmap;
	hr = factory->CreateBitmapFromMemory(
		width, height, GUID_WICPixelFormat32bppBGRA, width * 4,
		static_cast<UINT>(pixels.size()), pixels.data(), bitmap.GetAddressOf());
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：无法创建位图", hr);
		return false;
	}

	ComPtr<IWICStream> stream;
	hr = factory->CreateStream(stream.GetAddressOf());
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：无法创建输出流", hr);
		return false;
	}
	hr = stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE);
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：无法打开目标文件", hr);
		return false;
	}

	ComPtr<IWICBitmapEncoder> encoder;
	hr = factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.GetAddressOf());
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：无法创建 PNG 编码器", hr);
		return false;
	}
	hr = encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache);
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：无法初始化 PNG 编码器", hr);
		return false;
	}

	ComPtr<IWICBitmapFrameEncode> frame;
	hr = encoder->CreateNewFrame(frame.GetAddressOf(), nullptr);
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：无法创建 PNG 帧", hr);
		return false;
	}
	hr = frame->Initialize(nullptr);
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：无法初始化 PNG 帧", hr);
		return false;
	}
	hr = frame->SetSize(width, height);
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：无法设置图像尺寸", hr);
		return false;
	}
	WICPixelFormatGUID pixelFormat = GUID_WICPixelFormat32bppBGRA;
	hr = frame->SetPixelFormat(&pixelFormat);
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：无法设置像素格式", hr);
		return false;
	}
	hr = frame->WriteSource(bitmap.Get(), nullptr);
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：写入图像数据失败", hr);
		return false;
	}
	hr = frame->Commit();
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：提交 PNG 帧失败", hr);
		return false;
	}
	hr = encoder->Commit();
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：写入 PNG 文件失败", hr);
		return false;
	}
	return true;
}

}  // namespace shotmark::platform::win32
