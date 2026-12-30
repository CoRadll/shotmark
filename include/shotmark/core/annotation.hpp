#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "shotmark/core/selection.hpp"

namespace shotmark::core {

// 颜色：0xAARRGGBB（不透明色）。独立于 Direct2D 的 D2D1_COLOR_F，core 不碰平台类型。
using Color = std::uint32_t;

// 调色板六色：红（默认）、黄、绿、蓝、白、黑。
inline constexpr Color kPaletteRed = 0xFFFF3B30;
inline constexpr Color kPaletteYellow = 0xFFFFCC00;
inline constexpr Color kPaletteGreen = 0xFF34C759;
inline constexpr Color kPaletteBlue = 0xFF0A84FF;
inline constexpr Color kPaletteWhite = 0xFFFFFFFF;
inline constexpr Color kPaletteBlack = 0xFF000000;

// 标注类型：与工具条上的六个工具一一对应。
enum class AnnotationKind {
	Rectangle,
	Ellipse,
	Arrow,
	Brush,
	Text,
	Mosaic,
};

// 一条标注。只存原始参数，不存渲染结果（箭头翼点、像素化结果都在绘制时算）。
// 坐标都是物理像素的绝对屏幕坐标（选区整体移动时列表会整体平移）。
// 各类型用到的字段：
//   Rectangle / Ellipse : rect（已归一化并夹到选区）
//   Arrow               : tail（按下点）、tip（松开点）
//   Brush               : points（按顺序的采样点）
//   Text                : anchor（左上角锚点）、text（'\n' 换行）、color
//   Mosaic              : rect（要打码的区域）；color 不用
struct Annotation {
	AnnotationKind kind = AnnotationKind::Rectangle;
	Color color = kPaletteWhite;
	Rect rect{};
	Point tail{};
	Point tip{};
	std::vector<Point> points;
	Point anchor{};
	std::wstring text;

	friend bool operator==(const Annotation&, const Annotation&) = default;
};

// 已落定标注的列表：按画的先后顺序追加，撤销就是从末尾删一条。
// 拖拽中的预览不入列表；新截图时 clear。不做重做、不支持删除中间某条。
class AnnotationList
{
public:
	void add(Annotation annotation);
	// 撤销最后一条：成功返回 true，空列表返回 false。
	bool undo() noexcept;
	void clear() noexcept;

	bool empty() const noexcept;
	std::size_t size() const noexcept;
	const Annotation& back() const noexcept;

	// 供绘制/导出遍历；顺序即绘制顺序。
	const std::vector<Annotation>& items() const noexcept;

	// 选区整体移动时调用：所有标注的坐标按同一个位移平移（颜色/文本不变）。
	void translateAll(int dx, int dy);

private:
	std::vector<Annotation> items_;
};

// 把矩形 r 的四条边夹进 selection 的范围（半开区间）；与 selection 没有交集时
// 退化成零宽/零高（right <= left 或 bottom <= top），调用方可据此判空。
// 只夹紧，不归一化——反向矩形请先交给 normalizeRect。
Rect clampRectToSelection(const Rect& r, const Rect& selection);

// 两个鼠标端点 → 归一化矩形（含端点像素，同 normalizeRect）并夹到 selection；
// 完全落在选区外时返回空矩形（right <= left 或 bottom <= top）。
Rect normalizeAndClampRect(Point a, Point b, const Rect& selection);

// 把点夹进 selection 的可绘制范围 [left, right-1] × [top, bottom-1]（含端点像素）。
// selection 为空（宽或高 <= 0）时原样返回 p。
Point clampPointToSelection(Point p, const Rect& selection);

// 文本换行规范化："\r\n" 与单独的 "\r" 统一成 '\n'（输入法/EDIT 控件给的换行可能是 CRLF）。
std::wstring normalizeNewlines(std::wstring text);

}  // namespace shotmark::core
