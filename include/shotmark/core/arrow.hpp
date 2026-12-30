#pragma once

#include <vector>

#include "shotmark/core/selection.hpp"

namespace shotmark::core {

// 计算箭头头部的两个翼点：
// tip = 箭尖（鼠标松开点），tail = 箭尾（按下点）；
// headLength = 沿箭杆方向的头部长度，headWidth = 两翼之间的总宽度（都是物理像素）。
// 约定：
//   - 返回 2 个翼点，顺序无关；tip == tail、headLength <= 0 或 headWidth <= 0 时返回空 vector。
//   - 方向向量 d = tip - tail，L = |d|，u = d / L，法向 n = (-u.y, u.x)。
//   - 底点 base = tip - u * h，h = min(headLength, L)（箭杆比头部短时头不越过箭尾）。
//   - 两翼点 = base ± n * (headWidth / 2)，坐标四舍五入（std::lround）成整数。
std::vector<Point> arrowHeadPoints(Point tip, Point tail, float headLength, float headWidth);

}  // namespace shotmark::core
