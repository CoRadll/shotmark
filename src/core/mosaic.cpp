#include "shotmark/core/mosaic.hpp"

#include <array>
#include <algorithm>

namespace shotmark::core 
{
// 待用户实现（第 1 步分工）：按 include/shotmark/core/mosaic.hpp 的约定实现。

	namespace
	{
		void pixelateBlock(CroppedImage& image, int bx, int by, int x1, int y1)
		{
			std::array<long long, 4> sum = {0, 0, 0, 0};
			std::size_t i = 0;
			const int count = (x1 - bx) * (y1 - by);
			for(int y = by; y < y1; ++y)
			{
				for(int x = bx; x < x1; ++x)
				{
					i = (y * image.width + x) * 4u;
					sum[0] += image.pixels[i];
					sum[1] += image.pixels[i + 1];
					sum[2] += image.pixels[i + 2];
					sum[3] += image.pixels[i + 3];
				}
			}
			sum[0] = sum[0] / count;
			sum[1] = sum[1] / count;
			sum[2] = sum[2] / count;
			sum[3] = sum[3] / count;

			for(int y = by; y < y1; ++y)
			{
				for(int x = bx; x < x1; ++x)
				{
					i = (y * image.width + x) * 4u;
					image.pixels[i] = static_cast<unsigned char>(sum[0]);
					image.pixels[i + 1] = static_cast<unsigned char>(sum[1]);
					image.pixels[i + 2] = static_cast<unsigned char>(sum[2]);
					image.pixels[i + 3] = static_cast<unsigned char>(sum[3]);
				}
			}
		}
	}

	void pixelateRegion(CroppedImage& image, const Rect& region, int blockSize)
	{
		if(region.right <= region.left || region.top >= region.bottom)
			return;
		if(image.pixels.empty() || image.width <= 0 || image.height <= 0)
			return;
		if(blockSize <= 0)
			return;

		const int left   = std::max(region.left, 0);
		const int top    = std::max(region.top, 0);
		const int right  = std::min(region.right, image.width);
		const int bottom = std::min(region.bottom, image.height);
		int x = left;
		int y = top;
		
		for(y = top; y < bottom; y += blockSize)
		{
			for(x = left; x < right; x += blockSize)
			{
				int x1 = std::min(x + blockSize, right);
				int y1 = std::min(y + blockSize, bottom);
				pixelateBlock(image, x, y, x1, y1);
			}
		}
	}
}  // namespace shotmark::core
