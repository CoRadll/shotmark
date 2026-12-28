#pragma once

#include <windows.h>

#include <vector>

namespace shotmark::platform::win32 {

// 一次主屏抓屏的结果：32 位 BGRA、top-down 像素，可直接交给 Direct2D 建位图。
class ScreenCapture {
public:
	ScreenCapture() = default;
	~ScreenCapture() = default;
	ScreenCapture(const ScreenCapture&) = delete;
	ScreenCapture& operator=(const ScreenCapture&) = delete;

	// 抓主屏当前画面：优先 DXGI Desktop Duplication，抓不到新帧时退回 GDI BitBlt。
	bool capture();
	void release();

	bool valid() const noexcept { return !pixels_.empty(); }
	int width() const noexcept { return width_; }
	int height() const noexcept { return height_; }
	const void* pixels() const noexcept { return pixels_.data(); }
	UINT pitch() const noexcept { return static_cast<UINT>(width_) * 4; }

private:
	bool captureWithDxgi();
	bool captureWithGdi();

	std::vector<unsigned char> pixels_;
	int width_ = 0;
	int height_ = 0;
};

}  // namespace shotmark::platform::win32
