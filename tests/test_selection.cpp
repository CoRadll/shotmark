#include <catch_amalgamated.hpp>

#include "shotmark/core/selection.hpp"

namespace {

using shotmark::core::HitTarget;
using shotmark::core::Point;
using shotmark::core::Rect;

// Catch2 的 REQUIRE 是宏，表达式里的花括号逗号会被当成宏参数分隔，包一层辅助函数。
Point P(int x, int y)
{
	return Point{x, y};
}

Rect R(int left, int top, int right, int bottom)
{
	return Rect{left, top, right, bottom};
}

}  // namespace

TEST_CASE("normalizeRect: 任意方向归一化并包含端点像素", "[selection]")
{
	using namespace shotmark::core;
	// 从 (10,20) 拖到 (40,60)：包含两端像素，半开区间为 [10,41) × [20,61)。
	REQUIRE(normalizeRect(P(10, 20), P(40, 60)) == R(10, 20, 41, 61));
	// 反向拖拽（右下 → 左上）。
	REQUIRE(normalizeRect(P(40, 60), P(10, 20)) == R(10, 20, 41, 61));
	// 只反一个轴。
	REQUIRE(normalizeRect(P(40, 20), P(10, 60)) == R(10, 20, 41, 61));
	// 两点相同：1×1。
	REQUIRE(normalizeRect(P(10, 20), P(10, 20)) == R(10, 20, 11, 21));
	// 纯横向/纵向。
	REQUIRE(normalizeRect(P(10, 20), P(20, 20)) == R(10, 20, 21, 21));
	REQUIRE(normalizeRect(P(10, 20), P(10, 30)) == R(10, 20, 11, 31));
	// 不处理屏幕边界：负坐标原样保留。
	REQUIRE(normalizeRect(P(-10, -10), P(5, 5)) == R(-10, -10, 6, 6));
}

TEST_CASE("clampRect: 四边夹进屏幕范围", "[selection]")
{
	using namespace shotmark::core;
	constexpr int kScreenW = 1920;
	constexpr int kScreenH = 1080;
	// 完全在屏内：不变。
	REQUIRE(clampRect(R(10, 10, 100, 80), kScreenW, kScreenH) == R(10, 10, 100, 80));
	// 左上越界。
	REQUIRE(clampRect(R(-10, -20, 50, 40), kScreenW, kScreenH) == R(0, 0, 50, 40));
	// 右下越界。
	REQUIRE(clampRect(R(1900, 1000, 2000, 1200), kScreenW, kScreenH) == R(1900, 1000, 1920, 1080));
	// 满屏边界合法。
	REQUIRE(clampRect(R(0, 0, kScreenW, kScreenH), kScreenW, kScreenH) == R(0, 0, kScreenW, kScreenH));
	// 完全在屏幕右侧外：退化成零宽（无效，由 isValidSelection 判断）。
	const Rect outsideRight = clampRect(R(2000, 100, 2100, 200), kScreenW, kScreenH);
	REQUIRE(outsideRight == R(1920, 100, 1920, 200));
	REQUIRE(!isValidSelection(outsideRight));
	// 完全在屏幕左上方外：退化成 0×0。
	REQUIRE(clampRect(R(-50, -50, -10, -10), kScreenW, kScreenH) == R(0, 0, 0, 0));
}

TEST_CASE("isValidSelection: 宽高下限 3×3", "[selection]")
{
	using namespace shotmark::core;
	REQUIRE(isValidSelection(R(0, 0, 3, 3)));
	REQUIRE(isValidSelection(R(100, 100, 1920, 1080)));
	REQUIRE(!isValidSelection(R(0, 0, 2, 3)));      // 宽 2
	REQUIRE(!isValidSelection(R(0, 0, 3, 2)));      // 高 2
	REQUIRE(!isValidSelection(R(0, 0, 2, 2)));
	REQUIRE(!isValidSelection(R(10, 10, 11, 21)));  // 1×11
	REQUIRE(!isValidSelection(R(10, 10, 50, 10)));  // 零高
	REQUIRE(!isValidSelection(R(10, 10, 5, 5)));    // 反的矩形
}

TEST_CASE("hitTestSelection: 角优先于边、边优先于内部", "[selection]")
{
	using namespace shotmark::core;
	const Rect r = R(100, 100, 300, 300);
	constexpr int kTol = 6;
	// 四个角：在容差带内、靠近两条边的地方。
	REQUIRE(hitTestSelection(r, P(102, 102), kTol) == HitTarget::TopLeft);
	REQUIRE(hitTestSelection(r, P(298, 102), kTol) == HitTarget::TopRight);
	REQUIRE(hitTestSelection(r, P(102, 298), kTol) == HitTarget::BottomLeft);
	REQUIRE(hitTestSelection(r, P(298, 298), kTol) == HitTarget::BottomRight);
	// 四条边的中段。
	REQUIRE(hitTestSelection(r, P(200, 102), kTol) == HitTarget::Top);
	REQUIRE(hitTestSelection(r, P(200, 298), kTol) == HitTarget::Bottom);
	REQUIRE(hitTestSelection(r, P(102, 200), kTol) == HitTarget::Left);
	REQUIRE(hitTestSelection(r, P(298, 200), kTol) == HitTarget::Right);
	// 内部（离四条边都超过容差）。
	REQUIRE(hitTestSelection(r, P(200, 200), kTol) == HitTarget::Inside);
	REQUIRE(hitTestSelection(r, P(107, 200), kTol) == HitTarget::Inside);  // 距左边 7 > 6
	// 角优先于边：贴着左上角内侧的点仍算 TopLeft。
	REQUIRE(hitTestSelection(r, P(104, 104), kTol) == HitTarget::TopLeft);
	// 角方形之外、仍在左边容差带内 → Left。
	REQUIRE(hitTestSelection(r, P(106, 107), kTol) == HitTarget::Left);
}

TEST_CASE("hitTestSelection: 容差边界与外部", "[selection]")
{
	using namespace shotmark::core;
	const Rect r = R(100, 100, 300, 300);
	constexpr int kTol = 6;
	// 正好贴在容差边界上：命中。
	REQUIRE(hitTestSelection(r, P(94, 94), kTol) == HitTarget::TopLeft);
	REQUIRE(hitTestSelection(r, P(306, 94), kTol) == HitTarget::TopRight);
	REQUIRE(hitTestSelection(r, P(94, 306), kTol) == HitTarget::BottomLeft);
	REQUIRE(hitTestSelection(r, P(306, 306), kTol) == HitTarget::BottomRight);
	REQUIRE(hitTestSelection(r, P(200, 94), kTol) == HitTarget::Top);
	REQUIRE(hitTestSelection(r, P(200, 306), kTol) == HitTarget::Bottom);
	REQUIRE(hitTestSelection(r, P(94, 200), kTol) == HitTarget::Left);
	REQUIRE(hitTestSelection(r, P(306, 200), kTol) == HitTarget::Right);
	// 再远 1 像素：落到外部。
	REQUIRE(hitTestSelection(r, P(93, 94), kTol) == HitTarget::None);
	REQUIRE(hitTestSelection(r, P(307, 94), kTol) == HitTarget::None);
	REQUIRE(hitTestSelection(r, P(200, 93), kTol) == HitTarget::None);
	REQUIRE(hitTestSelection(r, P(200, 307), kTol) == HitTarget::None);
	REQUIRE(hitTestSelection(r, P(93, 200), kTol) == HitTarget::None);
	REQUIRE(hitTestSelection(r, P(307, 200), kTol) == HitTarget::None);
	// 远离选区。
	REQUIRE(hitTestSelection(r, P(0, 0), kTol) == HitTarget::None);
	REQUIRE(hitTestSelection(r, P(50, 200), kTol) == HitTarget::None);
	// 内部靠近右边但在容差内 → Right；超出容差 → Inside。
	REQUIRE(hitTestSelection(r, P(296, 200), kTol) == HitTarget::Right);
	REQUIRE(hitTestSelection(r, P(293, 200), kTol) == HitTarget::Inside);
}

TEST_CASE("moveSelection: 整块平移并限制在屏幕内", "[selection]")
{
	using namespace shotmark::core;
	constexpr int kScreenW = 1920;
	constexpr int kScreenH = 1080;
	const Rect r = R(100, 100, 300, 200);  // 200×100
	// 普通平移。
	REQUIRE(moveSelection(r, 50, 30, kScreenW, kScreenH) == R(150, 130, 350, 230));
	REQUIRE(moveSelection(r, -30, 10, kScreenW, kScreenH) == R(70, 110, 270, 210));
	// 越左/上边：整块贴边，尺寸不变。
	REQUIRE(moveSelection(r, -200, 0, kScreenW, kScreenH) == R(0, 100, 200, 200));
	REQUIRE(moveSelection(r, -500, -500, kScreenW, kScreenH) == R(0, 0, 200, 100));
	// 越右/下边。
	REQUIRE(moveSelection(r, 2000, 2000, kScreenW, kScreenH) == R(1720, 980, 1920, 1080));
	REQUIRE(moveSelection(r, 3000, -3000, kScreenW, kScreenH) == R(1720, 0, 1920, 100));
	// 零位移：不动。
	REQUIRE(moveSelection(r, 0, 0, kScreenW, kScreenH) == r);
	// 满宽选区只能上下移动。
	const Rect fullWidth = R(0, 50, kScreenW, 150);
	REQUIRE(moveSelection(fullWidth, 100, 20, kScreenW, kScreenH) == R(0, 70, kScreenW, 170));
}

TEST_CASE("resizeSelection: 单边拖动只改对应边", "[selection]")
{
	using namespace shotmark::core;
	constexpr int kScreenW = 1920;
	constexpr int kScreenH = 1080;
	const Rect r = R(100, 100, 300, 200);
	// 左/上边直接取鼠标坐标，另一轴被忽略。
	REQUIRE(resizeSelection(r, HitTarget::Left, P(150, 500), kScreenW, kScreenH) == R(150, 100, 300, 200));
	REQUIRE(resizeSelection(r, HitTarget::Top, P(500, 120), kScreenW, kScreenH) == R(100, 120, 300, 200));
	// 右/下边取鼠标坐标 +1，光标所在像素被包含。
	REQUIRE(resizeSelection(r, HitTarget::Right, P(250, 500), kScreenW, kScreenH) == R(100, 100, 251, 200));
	REQUIRE(resizeSelection(r, HitTarget::Bottom, P(500, 150), kScreenW, kScreenH) == R(100, 100, 300, 151));
	// 拖左/上边到屏幕外 → 夹到 0；拖右/下边到屏幕外 → 夹到屏幕尺寸。
	REQUIRE(resizeSelection(r, HitTarget::Left, P(-50, 0), kScreenW, kScreenH) == R(0, 100, 300, 200));
	REQUIRE(resizeSelection(r, HitTarget::Top, P(0, -50), kScreenW, kScreenH) == R(100, 0, 300, 200));
	REQUIRE(resizeSelection(r, HitTarget::Right, P(3000, 0), kScreenW, kScreenH) == R(100, 100, 1920, 200));
	REQUIRE(resizeSelection(r, HitTarget::Bottom, P(0, 3000), kScreenW, kScreenH) == R(100, 100, 300, 1080));
	// 鼠标在屏幕最后一列/行：right/bottom 正好到 screenWidth/screenHeight。
	REQUIRE(resizeSelection(r, HitTarget::Right, P(1919, 0), kScreenW, kScreenH) == R(100, 100, 1920, 200));
	REQUIRE(resizeSelection(r, HitTarget::Bottom, P(0, 1079), kScreenW, kScreenH) == R(100, 100, 300, 1080));
}

TEST_CASE("resizeSelection: 四角同时改相邻两条边", "[selection]")
{
	using namespace shotmark::core;
	constexpr int kScreenW = 1920;
	constexpr int kScreenH = 1080;
	const Rect r = R(100, 100, 300, 200);
	// 左上：left=p.x，top=p.y。
	REQUIRE(resizeSelection(r, HitTarget::TopLeft, P(120, 130), kScreenW, kScreenH) == R(120, 130, 300, 200));
	// 右上：right=p.x+1，top=p.y。
	REQUIRE(resizeSelection(r, HitTarget::TopRight, P(400, 130), kScreenW, kScreenH) == R(100, 130, 401, 200));
	// 左下：left=p.x，bottom=p.y+1。
	REQUIRE(resizeSelection(r, HitTarget::BottomLeft, P(120, 300), kScreenW, kScreenH) == R(120, 100, 300, 301));
	// 右下：right=p.x+1，bottom=p.y+1。
	REQUIRE(resizeSelection(r, HitTarget::BottomRight, P(400, 300), kScreenW, kScreenH) == R(100, 100, 401, 301));
	// 往屏幕外拖：两条边各自夹紧。
	REQUIRE(resizeSelection(r, HitTarget::TopLeft, P(-10, -10), kScreenW, kScreenH) == R(0, 0, 300, 200));
	REQUIRE(resizeSelection(r, HitTarget::BottomRight, P(5000, 5000), kScreenW, kScreenH) == R(100, 100, 1920, 1080));
	REQUIRE(resizeSelection(r, HitTarget::TopRight, P(5000, -10), kScreenW, kScreenH) == R(100, 0, 1920, 200));
	REQUIRE(resizeSelection(r, HitTarget::BottomLeft, P(-10, 5000), kScreenW, kScreenH) == R(0, 100, 300, 1080));
}

TEST_CASE("resizeSelection: 拖过对边夹到最小尺寸且不翻转", "[selection]")
{
	using namespace shotmark::core;
	constexpr int kScreenW = 1920;
	constexpr int kScreenH = 1080;
	const Rect r = R(100, 100, 300, 200);
	// 左边往右拖过右边：停止在 right - 3，不翻转。
	REQUIRE(resizeSelection(r, HitTarget::Left, P(350, 150), kScreenW, kScreenH) == R(297, 100, 300, 200));
	REQUIRE(resizeSelection(r, HitTarget::Left, P(9999, 150), kScreenW, kScreenH) == R(297, 100, 300, 200));
	// 右边往左拖过左边：停止在 left + 3。
	REQUIRE(resizeSelection(r, HitTarget::Right, P(50, 150), kScreenW, kScreenH) == R(100, 100, 103, 200));
	REQUIRE(resizeSelection(r, HitTarget::Right, P(0, 150), kScreenW, kScreenH) == R(100, 100, 103, 200));
	// 右边刚好留出 3 像素宽（光标在 left+2 → right = left+3）。
	REQUIRE(resizeSelection(r, HitTarget::Right, P(102, 150), kScreenW, kScreenH) == R(100, 100, 103, 200));
	// 上/下边同理。
	REQUIRE(resizeSelection(r, HitTarget::Top, P(150, 250), kScreenW, kScreenH) == R(100, 197, 300, 200));
	REQUIRE(resizeSelection(r, HitTarget::Bottom, P(150, 50), kScreenW, kScreenH) == R(100, 100, 300, 103));
	// 角往对角方向拖过头：两条边都夹到最小。
	REQUIRE(resizeSelection(r, HitTarget::TopLeft, P(350, 350), kScreenW, kScreenH) == R(297, 197, 300, 200));
	REQUIRE(resizeSelection(r, HitTarget::BottomRight, P(0, 0), kScreenW, kScreenH) == R(100, 100, 103, 103));
}

TEST_CASE("resizeSelection: 非手柄返回原矩形", "[selection]")
{
	using namespace shotmark::core;
	const Rect r = R(100, 100, 300, 200);
	REQUIRE(resizeSelection(r, HitTarget::Inside, P(150, 150), 1920, 1080) == r);
	REQUIRE(resizeSelection(r, HitTarget::None, P(150, 150), 1920, 1080) == r);
}
