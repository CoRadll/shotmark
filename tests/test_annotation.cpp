#include <catch_amalgamated.hpp>

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "shotmark/core/annotation.hpp"
#include "shotmark/core/arrow.hpp"
#include "shotmark/core/imageCrop.hpp"
#include "shotmark/core/mosaic.hpp"

namespace {

using shotmark::core::Annotation;
using shotmark::core::AnnotationKind;
using shotmark::core::AnnotationList;
using shotmark::core::Color;
using shotmark::core::CroppedImage;
using shotmark::core::Point;
using shotmark::core::Rect;

using Pixel = std::array<unsigned char, 4>;  // 顺序 B, G, R, A

Point P(int x, int y)
{
	return Point{x, y};
}

Rect R(int left, int top, int right, int bottom)
{
	return Rect{left, top, right, bottom};
}

bool isEmptyRect(const Rect& r)
{
	return r.right <= r.left || r.bottom <= r.top;
}

// 判断返回的两个翼点（顺序无关）是否正好是 a、b。
bool hasWings(const std::vector<Point>& wings, Point a, Point b)
{
	if (wings.size() != 2)
		return false;
	return (wings[0] == a && wings[1] == b) || (wings[0] == b && wings[1] == a);
}

// 整幅图填同一个像素。
CroppedImage makeImage(int width, int height, Pixel fill)
{
	CroppedImage image;
	image.width = width;
	image.height = height;
	image.pixels.reserve(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);
	for (int i = 0; i < width * height; ++i) {
		image.pixels.push_back(fill[0]);
		image.pixels.push_back(fill[1]);
		image.pixels.push_back(fill[2]);
		image.pixels.push_back(fill[3]);
	}
	return image;
}

std::size_t offsetOf(const CroppedImage& image, int x, int y)
{
	return (static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) + static_cast<std::size_t>(x)) * 4u;
}

void setPixel(CroppedImage& image, int x, int y, Pixel p)
{
	const std::size_t i = offsetOf(image, x, y);
	image.pixels[i] = p[0];
	image.pixels[i + 1] = p[1];
	image.pixels[i + 2] = p[2];
	image.pixels[i + 3] = p[3];
}

Pixel pixelAt(const CroppedImage& image, int x, int y)
{
	const std::size_t i = offsetOf(image, x, y);
	return Pixel{image.pixels[i], image.pixels[i + 1], image.pixels[i + 2], image.pixels[i + 3]};
}

}  // namespace

TEST_CASE("调色板: 六色不透明且互不相同，默认色为白", "[annotation]")
{
	using namespace shotmark::core;
	const Color colors[] = {kPaletteRed, kPaletteYellow, kPaletteGreen, kPaletteBlue, kPaletteWhite, kPaletteBlack};
	for (Color c : colors)
		REQUIRE((c >> 24) == 0xFFu);
	for (std::size_t i = 0; i < 6; ++i)
		for (std::size_t j = i + 1; j < 6; ++j)
			REQUIRE(colors[i] != colors[j]);

	Annotation a{};
	REQUIRE(a.kind == AnnotationKind::Rectangle);
	REQUIRE(a.color == kPaletteWhite);
	REQUIRE(a.rect == Rect{});
	REQUIRE(a.points.empty());
	REQUIRE(a.text.empty());
}

TEST_CASE("AnnotationList: 按顺序追加，撤销删最后一条", "[annotation]")
{
	AnnotationList list;
	REQUIRE(list.empty());
	REQUIRE(list.size() == 0);
	REQUIRE_FALSE(list.undo());
	REQUIRE(list.empty());

	Annotation first{};
	first.kind = AnnotationKind::Rectangle;
	first.rect = R(10, 10, 30, 30);
	Annotation second{};
	second.kind = AnnotationKind::Text;
	second.anchor = P(5, 6);
	second.text = L"abc";

	list.add(first);
	list.add(second);
	REQUIRE(list.size() == 2);
	REQUIRE(list.items()[0] == first);
	REQUIRE(list.items()[1] == second);
	REQUIRE(list.back() == second);

	REQUIRE(list.undo());
	REQUIRE(list.size() == 1);
	REQUIRE(list.back() == first);

	REQUIRE(list.undo());
	REQUIRE(list.empty());
	REQUIRE_FALSE(list.undo());
}

TEST_CASE("AnnotationList: clear 清空列表", "[annotation]")
{
	AnnotationList list;
	Annotation a{};
	list.add(a);
	list.add(a);
	list.clear();
	REQUIRE(list.empty());
	REQUIRE(list.size() == 0);
	REQUIRE_FALSE(list.undo());
}

TEST_CASE("AnnotationList: translateAll 同步平移各类型标注的坐标", "[annotation]")
{
	using namespace shotmark::core;
	AnnotationList list;

	Annotation rectangle{};
	rectangle.kind = AnnotationKind::Rectangle;
	rectangle.color = kPaletteBlue;
	rectangle.rect = R(10, 20, 40, 60);
	Annotation ellipse{};
	ellipse.kind = AnnotationKind::Ellipse;
	ellipse.color = kPaletteGreen;
	ellipse.rect = R(110, 120, 140, 160);
	Annotation arrow{};
	arrow.kind = AnnotationKind::Arrow;
	arrow.color = kPaletteYellow;
	arrow.tail = P(100, 100);
	arrow.tip = P(150, 80);
	Annotation brush{};
	brush.kind = AnnotationKind::Brush;
	brush.color = kPaletteWhite;
	brush.points = {P(5, 6), P(7, 8), P(9, 10)};
	Annotation text{};
	text.kind = AnnotationKind::Text;
	text.color = kPaletteBlack;
	text.anchor = P(200, 210);
	text.text = L"你好\nworld";
	Annotation mosaic{};
	mosaic.kind = AnnotationKind::Mosaic;
	mosaic.rect = R(300, 310, 400, 410);

	list.add(rectangle);
	list.add(ellipse);
	list.add(arrow);
	list.add(brush);
	list.add(text);
	list.add(mosaic);

	list.translateAll(50, 10);

	const auto& items = list.items();
	REQUIRE(items.size() == 6);
	REQUIRE(items[0].rect == R(60, 30, 90, 70));
	REQUIRE(items[0].color == kPaletteBlue);
	REQUIRE(items[1].rect == R(160, 130, 190, 170));
	REQUIRE(items[2].tail == P(150, 110));
	REQUIRE(items[2].tip == P(200, 90));
	REQUIRE(items[2].color == kPaletteYellow);
	REQUIRE(items[3].points == std::vector<Point>{P(55, 16), P(57, 18), P(59, 20)});
	REQUIRE(items[3].color == kPaletteWhite);
	REQUIRE(items[4].anchor == P(250, 220));
	REQUIRE(items[4].text == L"你好\nworld");
	REQUIRE(items[4].color == kPaletteBlack);
	REQUIRE(items[5].rect == R(350, 320, 450, 420));
}

TEST_CASE("clampRectToSelection: 四边夹进选区", "[annotation]")
{
	using namespace shotmark::core;
	const Rect sel = R(100, 100, 300, 200);
	REQUIRE(clampRectToSelection(R(150, 120, 250, 180), sel) == R(150, 120, 250, 180));
	REQUIRE(clampRectToSelection(R(50, 120, 250, 180), sel) == R(100, 120, 250, 180));
	REQUIRE(clampRectToSelection(R(150, 120, 400, 180), sel) == R(150, 120, 300, 180));
	REQUIRE(clampRectToSelection(R(150, 50, 250, 300), sel) == R(150, 100, 250, 200));
	REQUIRE(isEmptyRect(clampRectToSelection(R(10, 10, 50, 50), sel)));
	REQUIRE(isEmptyRect(clampRectToSelection(R(320, 120, 400, 180), sel)));
	REQUIRE(clampRectToSelection(R(250, 150, 400, 300), sel) == R(250, 150, 300, 200));
}

TEST_CASE("normalizeAndClampRect: 反向拖拽归一化并夹进选区", "[annotation]")
{
	using namespace shotmark::core;
	const Rect sel = R(100, 100, 300, 200);
	// 反向拖拽（右下 → 左上），完全在选区内；含两端像素。
	REQUIRE(normalizeAndClampRect(P(250, 180), P(200, 120), sel) == R(200, 120, 251, 181));
	// 超出左上角的选区边界：夹到选区。
	REQUIRE(normalizeAndClampRect(P(50, 50), P(150, 150), sel) == R(100, 100, 151, 151));
	// 超出右下角。
	REQUIRE(normalizeAndClampRect(P(200, 150), P(400, 300), sel) == R(200, 150, 300, 200));
	// 完全在选区外：空矩形。
	REQUIRE(isEmptyRect(normalizeAndClampRect(P(10, 10), P(20, 20), sel)));
	REQUIRE(isEmptyRect(normalizeAndClampRect(P(320, 50), P(350, 80), sel)));
	// 右/下角正好贴选区边界合法。
	REQUIRE(normalizeAndClampRect(P(299, 199), P(299, 199), sel) == R(299, 199, 300, 200));
	// 两点跨出整个选区：结果就是选区本身。
	REQUIRE(normalizeAndClampRect(P(-50, -50), P(500, 500), sel) == sel);
}

TEST_CASE("clampPointToSelection: 夹到选区可绘制像素范围", "[annotation]")
{
	using namespace shotmark::core;
	const Rect sel = R(100, 100, 300, 200);
	REQUIRE(clampPointToSelection(P(150, 150), sel) == P(150, 150));
	REQUIRE(clampPointToSelection(P(0, 0), sel) == P(100, 100));
	REQUIRE(clampPointToSelection(P(500, 500), sel) == P(299, 199));
	REQUIRE(clampPointToSelection(P(350, 150), sel) == P(299, 150));
	REQUIRE(clampPointToSelection(P(150, 500), sel) == P(150, 199));
	// 空选区：原样返回。
	REQUIRE(clampPointToSelection(P(150, 150), R(100, 100, 100, 200)) == P(150, 150));
	REQUIRE(clampPointToSelection(P(150, 150), R(100, 100, 300, 100)) == P(150, 150));
}

TEST_CASE("normalizeNewlines: CRLF / CR / LF 统一成 LF", "[annotation]")
{
	using namespace shotmark::core;
	REQUIRE(normalizeNewlines(L"abc") == L"abc");
	REQUIRE(normalizeNewlines(L"a\r\nb") == L"a\nb");
	REQUIRE(normalizeNewlines(L"a\rb") == L"a\nb");
	REQUIRE(normalizeNewlines(L"a\n\nb") == L"a\n\nb");
	REQUIRE(normalizeNewlines(L"a\r\n\r\nb") == L"a\n\nb");
	REQUIRE(normalizeNewlines(L"\r\n") == L"\n");
	REQUIRE(normalizeNewlines(L"") == L"");
	REQUIRE(normalizeNewlines(L"中文\r\n测试\r尾") == L"中文\n测试\n尾");
	REQUIRE(normalizeNewlines(L"\r") == L"\n");
}

TEST_CASE("arrowHeadPoints: 水平向右的箭头", "[arrow]")
{
	using namespace shotmark::core;
	// tip(100,0)、tail(0,0)、头长 12、翼宽 12：底点 (88,0)，两翼上下各 6。
	const std::vector<Point> wings = arrowHeadPoints(P(100, 0), P(0, 0), 12.0f, 12.0f);
	REQUIRE(hasWings(wings, P(88, -6), P(88, 6)));
}

TEST_CASE("arrowHeadPoints: 垂直向下与斜向 45 度", "[arrow]")
{
	using namespace shotmark::core;
	// 向下：底点 (0,88)，两翼在水平方向各偏 6。
	REQUIRE(hasWings(arrowHeadPoints(P(0, 100), P(0, 0), 12.0f, 12.0f), P(-6, 88), P(6, 88)));
	// 斜向 45 度：按最接近的整数四舍五入。
	REQUIRE(hasWings(arrowHeadPoints(P(10, 10), P(0, 0), 12.0f, 12.0f), P(-3, 6), P(6, -3)));
}

TEST_CASE("arrowHeadPoints: 箭杆比头部短时，头不越过箭尾", "[arrow]")
{
	using namespace shotmark::core;
	// 箭杆长 3，小于 headLength 12：h 收缩到 3，底点正好落在 tail(0,0)。
	REQUIRE(hasWings(arrowHeadPoints(P(3, 0), P(0, 0), 12.0f, 6.0f), P(0, 3), P(0, -3)));
}

TEST_CASE("arrowHeadPoints: 退化或非正参数返回空", "[arrow]")
{
	using namespace shotmark::core;
	REQUIRE(arrowHeadPoints(P(5, 5), P(5, 5), 12.0f, 12.0f).empty());
	REQUIRE(arrowHeadPoints(P(100, 0), P(0, 0), 0.0f, 12.0f).empty());
	REQUIRE(arrowHeadPoints(P(100, 0), P(0, 0), -5.0f, 12.0f).empty());
	REQUIRE(arrowHeadPoints(P(100, 0), P(0, 0), 12.0f, 0.0f).empty());
	REQUIRE(arrowHeadPoints(P(100, 0), P(0, 0), 12.0f, -5.0f).empty());
}

TEST_CASE("pixelateRegion: 2×2 块内像素变为四通道平均色", "[mosaic]")
{
	using namespace shotmark::core;
	CroppedImage img = makeImage(4, 4, Pixel{0, 0, 0, 255});
	// 4×4 图按 2×2 分块；B=10*x、G=10*y、R=40、A=255。
	for (int y = 0; y < 4; ++y)
		for (int x = 0; x < 4; ++x)
			setPixel(img, x, y, Pixel{static_cast<unsigned char>(10 * x), static_cast<unsigned char>(10 * y), 40, 255});

	pixelateRegion(img, R(0, 0, 4, 4), 2);

	for (int y = 0; y < 4; ++y) {
		for (int x = 0; x < 4; ++x) {
			const int bx = (x / 2) * 2;
			const int by = (y / 2) * 2;
			const Pixel expected{static_cast<unsigned char>(10 * bx + 5), static_cast<unsigned char>(10 * by + 5), 40, 255};
			REQUIRE(pixelAt(img, x, y) == expected);
		}
	}
}

TEST_CASE("pixelateRegion: 边缘不足一整块时按块内实际像素平均", "[mosaic]")
{
	using namespace shotmark::core;
	CroppedImage img = makeImage(5, 3, Pixel{0, 0, 0, 255});
	// 5×3 图、2×2 块：列块宽 2/2/1，行块高 2/1。B=10*x、G=10*y、R=7、A=255。
	for (int y = 0; y < 3; ++y)
		for (int x = 0; x < 5; ++x)
			setPixel(img, x, y, Pixel{static_cast<unsigned char>(10 * x), static_cast<unsigned char>(10 * y), 7, 255});

	pixelateRegion(img, R(0, 0, 5, 3), 2);

	// 上两行：列块 2/2/1，行块高 2。
	REQUIRE(pixelAt(img, 0, 0) == Pixel{5, 5, 7, 255});
	REQUIRE(pixelAt(img, 1, 1) == Pixel{5, 5, 7, 255});
	REQUIRE(pixelAt(img, 2, 0) == Pixel{25, 5, 7, 255});
	REQUIRE(pixelAt(img, 3, 1) == Pixel{25, 5, 7, 255});
	REQUIRE(pixelAt(img, 4, 0) == Pixel{40, 5, 7, 255});
	REQUIRE(pixelAt(img, 4, 1) == Pixel{40, 5, 7, 255});
	// 最后一行只有 1 行高：G 平均为 20。
	REQUIRE(pixelAt(img, 0, 2) == Pixel{5, 20, 7, 255});
	REQUIRE(pixelAt(img, 1, 2) == Pixel{5, 20, 7, 255});
	REQUIRE(pixelAt(img, 2, 2) == Pixel{25, 20, 7, 255});
	REQUIRE(pixelAt(img, 3, 2) == Pixel{25, 20, 7, 255});
	REQUIRE(pixelAt(img, 4, 2) == Pixel{40, 20, 7, 255});
}

TEST_CASE("pixelateRegion: 块从 region 左上角对齐、不跨边界、不碰区域外像素", "[mosaic]")
{
	using namespace shotmark::core;
	const Pixel outside{250, 250, 250, 255};
	CroppedImage img = makeImage(6, 6, outside);
	// region = [1,5)×[1,4)：宽 4 高 3，块大小 2，最后一块行高只有 1。
	// 区域内 B=10*y+x、G=0、R=x、A=255，另取 x 和 y 都使平均数带 .5，验证向下取整。
	for (int y = 1; y <= 3; ++y)
		for (int x = 1; x <= 4; ++x)
			setPixel(img, x, y, Pixel{static_cast<unsigned char>(10 * y + x), 0, static_cast<unsigned char>(x), 255});

	pixelateRegion(img, R(1, 1, 5, 4), 2);

	// 每个块内的像素都变成该块的平均值（B 平均 16/18/31/33，R 平均 1/3/1/3）。
	const Pixel blocks[2][2] = {
		{Pixel{16, 0, 1, 255}, Pixel{18, 0, 3, 255}},  // y=1..2
		{Pixel{31, 0, 1, 255}, Pixel{33, 0, 3, 255}},  // y=3
	};
	for (int y = 1; y <= 3; ++y) {
		for (int x = 1; x <= 4; ++x) {
			const int bx = (x - 1) / 2;
			const int by = (y - 1) / 2;
			REQUIRE(pixelAt(img, x, y) == blocks[by][bx]);
		}
	}
	// region 外所有像素保持原值。
	for (int y = 0; y < 6; ++y) {
		for (int x = 0; x < 6; ++x) {
			const bool inside = x >= 1 && x < 5 && y >= 1 && y < 4;
			if (!inside)
				REQUIRE(pixelAt(img, x, y) == outside);
		}
	}
}

TEST_CASE("pixelateRegion: alpha 通道也参与平均", "[mosaic]")
{
	using namespace shotmark::core;
	CroppedImage img = makeImage(2, 2, Pixel{0, 0, 0, 0});
	setPixel(img, 0, 0, Pixel{10, 20, 30, 40});
	setPixel(img, 1, 0, Pixel{20, 40, 60, 80});
	setPixel(img, 0, 1, Pixel{30, 60, 90, 120});
	setPixel(img, 1, 1, Pixel{40, 80, 120, 160});

	pixelateRegion(img, R(0, 0, 2, 2), 2);

	for (int y = 0; y < 2; ++y)
		for (int x = 0; x < 2; ++x)
			REQUIRE(pixelAt(img, x, y) == Pixel{25, 50, 75, 100});
}

TEST_CASE("pixelateRegion: 非法参数不修改图像", "[mosaic]")
{
	using namespace shotmark::core;
	CroppedImage img = makeImage(4, 3, Pixel{1, 2, 3, 4});
	setPixel(img, 1, 1, Pixel{9, 8, 7, 6});
	const std::vector<unsigned char> original = img.pixels;

	pixelateRegion(img, R(0, 0, 4, 3), 0);
	REQUIRE(img.pixels == original);
	pixelateRegion(img, R(0, 0, 4, 3), -2);
	REQUIRE(img.pixels == original);
	pixelateRegion(img, R(1, 1, 1, 3), 2);  // 零宽
	REQUIRE(img.pixels == original);
	pixelateRegion(img, R(1, 1, 3, 1), 2);  // 零高
	REQUIRE(img.pixels == original);
	pixelateRegion(img, R(3, 1, 1, 3), 2);  // 反向矩形
	REQUIRE(img.pixels == original);
	// 越界但与图像有交叠的 region 先裁剪再处理，见下一条用例。
	pixelateRegion(img, R(4, 0, 6, 2), 2);  // 完全在图像右侧外
	REQUIRE(img.pixels == original);
	pixelateRegion(img, R(0, 3, 2, 5), 2);  // 完全在图像下方外
	REQUIRE(img.pixels == original);
	pixelateRegion(img, R(-5, -5, -1, -1), 2);  // 完全在图像左上方外
	REQUIRE(img.pixels == original);

	CroppedImage empty;  // 空图
	pixelateRegion(empty, R(0, 0, 0, 0), 2);
	REQUIRE(empty.pixels.empty());

	CroppedImage noPixels;
	noPixels.width = 2;
	noPixels.height = 2;
	pixelateRegion(noPixels, R(0, 0, 2, 2), 2);
	REQUIRE(noPixels.pixels.empty());
}

TEST_CASE("pixelateRegion: region 越出图像时裁剪到图像范围再处理", "[mosaic]")
{
	using namespace shotmark::core;
	// 情况一：左上越界。4×4 图，region [-1,2)×[-1,2) 裁剪后为 [0,2)×[0,2)，正好一个 2×2 块。
	// 像素 B=10*y+x、G=0、R=7、A=255；块内 B 平均 = (0+1+10+11)/4 = 5（22/4 向下取整）。
	{
		CroppedImage img = makeImage(4, 4, Pixel{0, 0, 7, 255});
		for (int y = 0; y < 4; ++y)
			for (int x = 0; x < 4; ++x)
				setPixel(img, x, y, Pixel{static_cast<unsigned char>(10 * y + x), 0, 7, 255});

		pixelateRegion(img, R(-1, -1, 2, 2), 2);

		for (int y = 0; y < 4; ++y) {
			for (int x = 0; x < 4; ++x) {
				const bool inClamped = x < 2 && y < 2;
				if (inClamped)
					REQUIRE(pixelAt(img, x, y) == Pixel{5, 0, 7, 255});
				else
					REQUIRE(pixelAt(img, x, y) == Pixel{static_cast<unsigned char>(10 * y + x), 0, 7, 255});
			}
		}
	}
	// 情况二：右下越界。5×4 图，region [2,8)×[1,6) 裁剪后为 [2,5)×[1,4)（3×3）。
	// blockSize 4 → 整个裁剪区域是一块；B 求和 = 207，平均 207/9 = 23。
	{
		CroppedImage img = makeImage(5, 4, Pixel{0, 0, 7, 255});
		for (int y = 0; y < 4; ++y)
			for (int x = 0; x < 5; ++x)
				setPixel(img, x, y, Pixel{static_cast<unsigned char>(10 * y + x), 0, 7, 255});

		pixelateRegion(img, R(2, 1, 8, 6), 4);

		for (int y = 0; y < 4; ++y) {
			for (int x = 0; x < 5; ++x) {
				const bool inClamped = x >= 2 && x < 5 && y >= 1 && y < 4;
				if (inClamped)
					REQUIRE(pixelAt(img, x, y) == Pixel{23, 0, 7, 255});
				else
					REQUIRE(pixelAt(img, x, y) == Pixel{static_cast<unsigned char>(10 * y + x), 0, 7, 255});
			}
		}
	}
	// 情况三：块网格从裁剪后的区域左上角对齐。6×4 图，region [-1,2,5,4) 裁剪后为 [0,2,5,4)
	// （宽 5、高 2），blockSize 2 → 列块 [0,2)、[2,4)、[4,5)：B 平均分别 25(102/4)、27(110/4)、29(58/2)。
	{
		CroppedImage img = makeImage(6, 4, Pixel{0, 0, 7, 255});
		for (int y = 0; y < 4; ++y)
			for (int x = 0; x < 6; ++x)
				setPixel(img, x, y, Pixel{static_cast<unsigned char>(10 * y + x), 0, 7, 255});

		pixelateRegion(img, R(-1, 2, 5, 4), 2);

		for (int y = 2; y < 4; ++y) {
			for (int x = 0; x < 5; ++x) {
				const unsigned char expectedB = (x < 2) ? 25 : ((x < 4) ? 27 : 29);
				REQUIRE(pixelAt(img, x, y) == Pixel{expectedB, 0, 7, 255});
			}
		}
		// 裁剪区域外（y<2 或 x=5）不动。
		for (int y = 0; y < 4; ++y) {
			for (int x = 0; x < 6; ++x) {
				const bool inClamped = x < 5 && y >= 2 && y < 4;
				if (!inClamped)
					REQUIRE(pixelAt(img, x, y) == Pixel{static_cast<unsigned char>(10 * y + x), 0, 7, 255});
			}
		}
	}
}

TEST_CASE("pixelateRegion: blockSize 为 1 时像素不变", "[mosaic]")
{
	using namespace shotmark::core;
	CroppedImage img = makeImage(3, 2, Pixel{1, 2, 3, 255});
	setPixel(img, 1, 0, Pixel{10, 20, 30, 40});
	setPixel(img, 2, 1, Pixel{50, 60, 70, 80});
	const std::vector<unsigned char> original = img.pixels;

	pixelateRegion(img, R(0, 0, 3, 2), 1);

	REQUIRE(img.pixels == original);
}
