#pragma once

#include "shotmark/core/imageCrop.hpp"
#include "shotmark/core/selection.hpp"

namespace shotmark::core {

// 马赛克：把 image 里 region 区域就地像素化。
// image 是 32 位 BGRA、top-down、紧密排列（pitch = width*4）。
// region 为图像内坐标、半开区间。越界部分先裁剪掉：region 与图像范围 [0,width)×[0,height)
// 求交，只处理交叠部分；块网格从裁剪后的区域左上角对齐，blockSize×blockSize 一块，
// 块不跨该区域边界；每块 B/G/R/A 四个通道分别取平均（整数求和后整数除法，向下取整），
// 再把平均值写回该块所有像素。边缘不足一整块时按块内实际像素求平均，不取块外像素。
// 直接返回、不修改 image 的情况：裁剪后区域为空（含 region 本身为空/反向、完全在图像外）、
// blockSize <= 0、image.pixels 为空、宽高 <= 0。
void pixelateRegion(CroppedImage& image, const Rect& region, int blockSize);

}  // namespace shotmark::core
