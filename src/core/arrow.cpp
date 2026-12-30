#include "shotmark/core/arrow.hpp"

#include <cmath>

namespace shotmark::core 
{
// 待用户实现（第 1 步分工）：按 include/shotmark/core/arrow.hpp 的约定实现。
	std::vector<Point> arrowHeadPoints(Point tip, Point tail, float headLength, float headWidth)
	{
		if(tip == tail || headLength <= 0 || headWidth <= 0)
			return {};
		const float vx = static_cast<float>(tip.x - tail.x);
		const float vy = static_cast<float>(tip.y - tail.y);
		const float length = std::hypot(vx, vy);
		const float ux = vx / length;
		const float uy = vy / length;
		const float nx = -uy;
		const float ny = ux;
		const float bx = tip.x - ux * std::min(length, headLength);
		const float by = tip.y - uy * std::min(length, headLength);
		Point p1{static_cast<int>(std::lround(bx + nx * (headWidth / 2))),
				static_cast<int>(std::lround(by + ny * (headWidth / 2)))};
		Point p2{static_cast<int>(std::lround(bx - nx * (headWidth / 2))),
				static_cast<int>(std::lround(by - ny * (headWidth / 2)))};
		return {p1, p2};
	}
}  // namespace shotmark::core
