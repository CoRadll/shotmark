#pragma once

namespace shotmark::core {

// 屏幕上的一个像素坐标（物理像素；左上角为 (0,0)，x 向右、y 向下）。
struct Point {
	int x = 0;
	int y = 0;
	friend bool operator==(const Point&, const Point&) = default;
};

// 选区矩形，半开区间 [left, right) × [top, bottom)：宽 = right - left，高 = bottom - top。
// 坐标都是物理像素；right 可以等于 screenWidth，bottom 可以等于 screenHeight。
struct Rect {
	int left = 0;
	int top = 0;
	int right = 0;
	int bottom = 0;
	friend bool operator==(const Rect&, const Rect&) = default;
};

// 合法选区的最小宽高（像素）。新建或调整后的矩形宽高小于它视为无效。
inline constexpr int kMinSelectionSize = 3;

// 鼠标点命中的位置。四个单边 + 四个角；Inside 表示点在选区内部（可拖动移动），
// None 表示不在任何手柄上（空白处按下会开始新框选）。
enum class HitTarget {
	None,
	Inside,
	Top,
	Bottom,
	Left,
	Right,
	TopLeft,
	TopRight,
	BottomLeft,
	BottomRight,
};

// 把两个鼠标点转成覆盖这两个点（含两端像素）的最小半开矩形。
// 允许反向拖拽（起点在终点右下方时自动归一化）；不处理屏幕边界（交给 clampRect）。
// 例：normalizeRect({10,10}, {40,60}) == {10,10,41,61}；两点相同得到 1×1 的矩形。
Rect normalizeRect(Point a, Point b);

// 把矩形的四条边分别夹进 [0, screenWidth] / [0, screenHeight]。
// 完全落在屏幕外时会退化成零宽/零高，不保证结果有效；用 isValidSelection 判断。
Rect clampRect(const Rect& r, int screenWidth, int screenHeight);

// 宽 >= kMinSelectionSize 且高 >= kMinSelectionSize。
bool isValidSelection(const Rect& r);

// 命中测试。判定顺序：四个角 → 四条边 → 内部（半开区间）→ None。
// 角：|p.x - 对应边| <= tolerance 且 |p.y - 对应边| <= tolerance；
// 边：|p 到该边的距离| <= tolerance 且另一坐标落在该边的 [left,right] 或 [top,bottom] 范围内；
// tolerance 是边线/角点向两侧各延伸的命中像素数。内部由 Inside 表示，与 None 区分。
HitTarget hitTestSelection(const Rect& r, Point p, int tolerance);

// 整块平移：宽高不变，结果整块留在 [0, screenWidth] × [0, screenHeight] 内。
// dx/dy 相对当前 r 的位移（调用方一般传「当前鼠标点 - 按下时鼠标点」，并从按下时的原始矩形起算）。
Rect moveSelection(const Rect& r, int dx, int dy, int screenWidth, int screenHeight);

// 按拖动的手柄 handle 和鼠标当前点 p 算新矩形；只改 handle 对应的边（角改相邻两条），
// 其余边不变。边界取点约定与 normalizeRect 一致：Left/Top 取 p.x/p.y，
// Right/Bottom 取 p.x+1/p.y+1（光标所在像素被包含）。
// 新边同时受屏幕范围和最小尺寸约束：拖过对边时夹到 kMinSelectionSize，不翻转。
// handle 为 Inside 或 None 时原样返回 r。
Rect resizeSelection(const Rect& r, HitTarget handle, Point p, int screenWidth, int screenHeight);

}  // namespace shotmark::core
