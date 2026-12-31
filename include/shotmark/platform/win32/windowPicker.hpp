#pragma once

#include <windows.h>

#include <optional>

#include "shotmark/core/selection.hpp"

namespace shotmark::platform::win32 {

// 在屏幕坐标 screenPoint 处找鼠标下最上层的可选窗口，返回它的视觉边界（屏幕物理像素）。
// 按 Z 序从上往下枚举顶层窗口，第一个包住该点的候选胜出。
// 过滤：本进程窗口、不可见、最小化、DWM cloaked、tool window、桌面与任务栏。
// 没有合适窗口时返回 std::nullopt。返回的矩形尚未裁剪到屏幕，由调用方处理。
std::optional<core::Rect> windowRectAt(core::Point screenPoint);

}  // namespace shotmark::platform::win32
