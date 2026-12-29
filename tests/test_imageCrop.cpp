#include <catch_amalgamated.hpp>

#include <cstddef>
#include <vector>

#include "shotmark/core/imageCrop.hpp"

namespace {

using shotmark::core::CroppedImage;
using shotmark::core::ImageView;
using shotmark::core::Rect;

// 每个像素的 4 个字节都由坐标和通道决定，便于检查行序、列序以及 alpha 是否被改动。
unsigned char payload(int x, int y, int channel)
{
	return static_cast<unsigned char>((x * 11 + y * 37 + channel * 53) & 0xFF);
}

// width×height 的 BGRA 图像，pitch 可大于 width*4；行尾填充写 0xEE，用来确认裁切不会把填充带进结果。
std::vector<unsigned char> makeSource(int width, int height, std::size_t pitch)
{
	std::vector<unsigned char> pixels(pitch * static_cast<std::size_t>(height), 0xEE);
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			for (int c = 0; c < 4; ++c) {
				pixels[static_cast<std::size_t>(y) * pitch + static_cast<std::size_t>(x) * 4 + c] =
					payload(x, y, c);
			}
		}
	}
	return pixels;
}

// 从源坐标 (left, top) 起、宽 width 高 height 的期望输出：紧密排列的 BGRA。
std::vector<unsigned char> expectedPixels(int left, int top, int width, int height)
{
	std::vector<unsigned char> pixels;
	pixels.reserve(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			for (int c = 0; c < 4; ++c) {
				pixels.push_back(payload(left + x, top + y, c));
			}
		}
	}
	return pixels;
}

Rect R(int left, int top, int right, int bottom)
{
	return Rect{left, top, right, bottom};
}

bool isEmpty(const CroppedImage& image)
{
	return image.width == 0 && image.height == 0 && image.pixels.empty();
}

}  // namespace

TEST_CASE("cropSelection: 基本裁切保留像素顺序与全部字节", "[imageCrop]")
{
	using namespace shotmark::core;
	const int width = 4;
	const int height = 3;
	const std::size_t pitch = static_cast<std::size_t>(width) * 4u;
	const std::vector<unsigned char> pixels = makeSource(width, height, pitch);
	const ImageView source{pixels.data(), width, height, pitch};

	const CroppedImage out = cropSelection(source, R(1, 1, 3, 3));
	REQUIRE(out.width == 2);
	REQUIRE(out.height == 2);
	REQUIRE(out.pixels == expectedPixels(1, 1, 2, 2));
}

TEST_CASE("cropSelection: 源图行尾填充被跳过，输出行紧密排列", "[imageCrop]")
{
	using namespace shotmark::core;
	const int width = 3;
	const int height = 2;
	const std::size_t pitch = static_cast<std::size_t>(width) * 4u + 8u;  // 行尾多 8 字节填充
	const std::vector<unsigned char> pixels = makeSource(width, height, pitch);
	const ImageView source{pixels.data(), width, height, pitch};

	const CroppedImage out = cropSelection(source, R(1, 0, 3, 2));
	REQUIRE(out.width == 2);
	REQUIRE(out.height == 2);
	REQUIRE(out.pixels.size() == 2u * 2u * 4u);
	REQUIRE(out.pixels == expectedPixels(1, 0, 2, 2));
}

TEST_CASE("cropSelection: 整图复制等于源图像素", "[imageCrop]")
{
	using namespace shotmark::core;
	const int width = 5;
	const int height = 4;
	const std::size_t pitch = static_cast<std::size_t>(width) * 4u;
	const std::vector<unsigned char> pixels = makeSource(width, height, pitch);
	const ImageView source{pixels.data(), width, height, pitch};

	const CroppedImage out = cropSelection(source, R(0, 0, width, height));
	REQUIRE(out.width == width);
	REQUIRE(out.height == height);
	REQUIRE(out.pixels.size() == pixels.size());
	REQUIRE(out.pixels == pixels);
}

TEST_CASE("cropSelection: 单像素、单行、单列", "[imageCrop]")
{
	using namespace shotmark::core;
	const int width = 4;
	const int height = 3;
	const std::size_t pitch = static_cast<std::size_t>(width) * 4u;
	const std::vector<unsigned char> pixels = makeSource(width, height, pitch);
	const ImageView source{pixels.data(), width, height, pitch};

	const CroppedImage single = cropSelection(source, R(2, 1, 3, 2));
	REQUIRE(single.width == 1);
	REQUIRE(single.height == 1);
	REQUIRE(single.pixels == expectedPixels(2, 1, 1, 1));

	const CroppedImage row = cropSelection(source, R(0, 1, 4, 2));
	REQUIRE(row.width == 4);
	REQUIRE(row.height == 1);
	REQUIRE(row.pixels == expectedPixels(0, 1, 4, 1));

	const CroppedImage col = cropSelection(source, R(2, 0, 3, 3));
	REQUIRE(col.width == 1);
	REQUIRE(col.height == 3);
	REQUIRE(col.pixels == expectedPixels(2, 0, 1, 3));
}

TEST_CASE("cropSelection: 越界或空选区返回空图", "[imageCrop]")
{
	using namespace shotmark::core;
	const int width = 4;
	const int height = 3;
	const std::size_t pitch = static_cast<std::size_t>(width) * 4u;
	const std::vector<unsigned char> pixels = makeSource(width, height, pitch);
	const ImageView source{pixels.data(), width, height, pitch};

	CHECK(isEmpty(cropSelection(source, R(-1, 0, 2, 2))));   // 左边越界
	CHECK(isEmpty(cropSelection(source, R(0, -1, 2, 2))));   // 上边越界
	CHECK(isEmpty(cropSelection(source, R(0, 0, 5, 2))));    // 右边越界
	CHECK(isEmpty(cropSelection(source, R(0, 0, 2, 4))));    // 下边越界
	CHECK(isEmpty(cropSelection(source, R(2, 1, 2, 3))));    // 零宽
	CHECK(isEmpty(cropSelection(source, R(0, 1, 2, 1))));    // 零高
	CHECK(isEmpty(cropSelection(source, R(3, 0, 1, 2))));    // 反向矩形
}

TEST_CASE("cropSelection: 源参数非法返回空图", "[imageCrop]")
{
	using namespace shotmark::core;
	const int width = 4;
	const int height = 3;
	const std::size_t pitch = static_cast<std::size_t>(width) * 4u;
	const std::vector<unsigned char> pixels = makeSource(width, height, pitch);
	const Rect full = R(0, 0, width, height);

	CHECK(isEmpty(cropSelection(ImageView{nullptr, width, height, pitch}, full)));
	CHECK(isEmpty(cropSelection(ImageView{pixels.data(), 0, height, 0}, full)));
	CHECK(isEmpty(cropSelection(ImageView{pixels.data(), width, 0, pitch}, full)));
	CHECK(isEmpty(cropSelection(ImageView{pixels.data(), -1, height, pitch}, full)));
	CHECK(isEmpty(cropSelection(ImageView{pixels.data(), width, -1, pitch}, full)));
	CHECK(isEmpty(cropSelection(ImageView{pixels.data(), width, height, pitch - 1u}, full)));  // pitch 小于 width*4

	const CroppedImage ok = cropSelection(ImageView{pixels.data(), width, height, pitch}, full);
	REQUIRE(ok.width == width);
	REQUIRE(ok.height == height);
}
