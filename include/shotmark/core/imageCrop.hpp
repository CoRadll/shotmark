#pragma once

#include <cstddef>
#include <vector>

#include "shotmark/core/selection.hpp"

namespace shotmark::core {

// 输入图像视图：32 位 BGRA、top-down（第一行在内存最前面）。
// pitch 是每行字节数，可以大于 width*4（行尾有填充/对齐字节）。
struct ImageView {
	const unsigned char* pixels = nullptr;
	int width = 0;
	int height = 0;
	std::size_t pitch = 0;
};

// 裁切结果：32 位 BGRA、top-down、每行紧密排列（行步长固定为 width*4，不保留源图的行尾填充）。
struct CroppedImage {
	int width = 0;
	int height = 0;
	std::vector<unsigned char> pixels;
	friend bool operator==(const CroppedImage&, const CroppedImage&) = default;
};

// 从 source 中裁出 selection 区域。
// 要求 selection 严格落在源图内（left/top >= 0、right <= width、bottom <= height、right > left、bottom > top）；
// 越界、空矩形、source 为空、宽高或 pitch 非法时返回空图（width == height == 0、pixels 为空）。
// 只做像素搬运：字节原样拷贝（BGRA 含 alpha 都不改），不检查 kMinSelectionSize，不夹紧 selection。
CroppedImage cropSelection(const ImageView& source, const Rect& selection);

}  // namespace shotmark::core
