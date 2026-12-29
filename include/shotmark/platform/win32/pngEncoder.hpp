#pragma once

#include <windows.h>

#include <string>

#include "shotmark/core/imageCrop.hpp"

namespace shotmark::platform::win32 {

// 把裁切好的 BGRA 图像用 WIC 编码写成 PNG 文件；alpha 统一置 255。
// 成功返回 true；失败返回 false 并填 error。
bool savePng(const std::wstring& path, const core::CroppedImage& image, std::wstring& error);

}  // namespace shotmark::platform::win32
