#include "shotmark/platform/win32/clipboard.hpp"

#include <cstring>

namespace shotmark::platform::win32 {
namespace {

constexpr int kOpenClipboardRetries = 5;
constexpr DWORD kRetryDelayMs = 20;

std::wstring formatWin32Error(const wchar_t* what, DWORD code)
{
	return std::wstring(what) + L"（错误码 " + std::to_wstring(code) + L"）";
}

// 构造一块自底向上、32 位 BGRA 的 DIB 内存：头部 + 像素。
// 拷贝时把每个像素的 alpha 字节置 255（R8）。
template <typename Header>
HGLOBAL buildDib(const core::CroppedImage& image, const Header& header, std::wstring& error)
{
	const std::size_t rowBytes = static_cast<std::size_t>(image.width) * 4u;
	const std::size_t pixelBytes = rowBytes * static_cast<std::size_t>(image.height);
	const std::size_t totalBytes = sizeof(Header) + pixelBytes;

	HGLOBAL handle = GlobalAlloc(GMEM_MOVEABLE, totalBytes);
	if (handle == nullptr) {
		error = formatWin32Error(L"复制失败：GlobalAlloc 失败", GetLastError());
		return nullptr;
	}
	void* locked = GlobalLock(handle);
	if (locked == nullptr) {
		error = formatWin32Error(L"复制失败：GlobalLock 失败", GetLastError());
		GlobalFree(handle);
		return nullptr;
	}

	auto* bytes = static_cast<unsigned char*>(locked);
	std::memcpy(bytes, &header, sizeof(Header));
	unsigned char* dst = bytes + sizeof(Header);
	const unsigned char* src = image.pixels.data();
	for (int y = 0; y < image.height; ++y) {
		// DIB 自底向上：输出的第 y 行来自图像的第 (height - 1 - y) 行。
		const unsigned char* row = src + static_cast<std::size_t>(image.height - 1 - y) * rowBytes;
		unsigned char* out = dst + static_cast<std::size_t>(y) * rowBytes;
		std::memcpy(out, row, rowBytes);
		for (int x = 0; x < image.width; ++x) {
			out[static_cast<std::size_t>(x) * 4u + 3u] = 0xFF;
		}
	}

	GlobalUnlock(handle);
	return handle;
}

}  // namespace

bool writeImageToClipboard(HWND owner, const core::CroppedImage& image, std::wstring& error)
{
	if (image.width <= 0 || image.height <= 0 ||
		image.pixels.size() < static_cast<std::size_t>(image.width) *
			static_cast<std::size_t>(image.height) * 4u) {
		error = L"复制失败：图像数据为空。";
		return false;
	}

	const DWORD imageBytes = static_cast<DWORD>(
		static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) * 4u);

	BITMAPV5HEADER v5{};
	v5.bV5Size = sizeof(BITMAPV5HEADER);
	v5.bV5Width = image.width;
	v5.bV5Height = image.height;  // 正数：自底向上
	v5.bV5Planes = 1;
	v5.bV5BitCount = 32;
	v5.bV5Compression = BI_BITFIELDS;
	v5.bV5SizeImage = imageBytes;
	v5.bV5RedMask = 0x00FF0000;
	v5.bV5GreenMask = 0x0000FF00;
	v5.bV5BlueMask = 0x000000FF;
	v5.bV5AlphaMask = 0xFF000000;
	v5.bV5CSType = LCS_WINDOWS_COLOR_SPACE;
	v5.bV5Intent = LCS_GM_IMAGES;

	BITMAPINFOHEADER bi{};
	bi.biSize = sizeof(BITMAPINFOHEADER);
	bi.biWidth = image.width;
	bi.biHeight = image.height;  // 正数：自底向上
	bi.biPlanes = 1;
	bi.biBitCount = 32;
	bi.biCompression = BI_RGB;
	bi.biSizeImage = imageBytes;

	HGLOBAL dibV5 = buildDib(image, v5, error);
	if (dibV5 == nullptr) {
		return false;
	}
	HGLOBAL dib = buildDib(image, bi, error);
	if (dib == nullptr) {
		GlobalFree(dibV5);
		return false;
	}

	bool opened = OpenClipboard(owner) != FALSE;
	if (!opened) {
		DWORD lastError = GetLastError();
		for (int attempt = 0; attempt < kOpenClipboardRetries; ++attempt) {
			Sleep(kRetryDelayMs);
			if (OpenClipboard(owner)) {
				opened = true;
				break;
			}
			lastError = GetLastError();
		}
		if (!opened) {
			error = formatWin32Error(L"复制失败：无法打开剪贴板，可能被其他程序占用", lastError);
			GlobalFree(dibV5);
			GlobalFree(dib);
			return false;
		}
	}

	if (!EmptyClipboard()) {
		error = formatWin32Error(L"复制失败：清空剪贴板失败", GetLastError());
		CloseClipboard();
		GlobalFree(dibV5);
		GlobalFree(dib);
		return false;
	}
	if (SetClipboardData(CF_DIBV5, dibV5) == nullptr) {
		error = formatWin32Error(L"复制失败：写入 CF_DIBV5 失败", GetLastError());
		CloseClipboard();
		GlobalFree(dibV5);
		GlobalFree(dib);
		return false;
	}
	// 从 SetClipboardData 成功起，这块内存归系统所有，不能再 GlobalFree。
	dibV5 = nullptr;
	if (SetClipboardData(CF_DIB, dib) == nullptr) {
		error = formatWin32Error(L"复制失败：写入 CF_DIB 失败", GetLastError());
		CloseClipboard();
		GlobalFree(dib);
		return false;
	}
	dib = nullptr;
	CloseClipboard();
	return true;
}

}  // namespace shotmark::platform::win32
