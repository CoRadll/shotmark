#pragma once

#include <windows.h>

#include <string>

#include "shotmark/core/imageCrop.hpp"

namespace shotmark::platform::win32 {

// 把图像以 CF_DIBV5 + CF_DIB 同时写入剪贴板（R8）。成功返回 true；失败返回 false 并填 error。
// 两份数据都是自底向上 32 位 BGRA、alpha 置 255；不写 PNG 剪贴板格式。
// OpenClipboard 失败时重试 5 次、间隔 20ms（R9）。
bool writeImageToClipboard(HWND owner, const core::CroppedImage& image, std::wstring& error);

}  // namespace shotmark::platform::win32
