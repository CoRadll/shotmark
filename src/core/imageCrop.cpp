#include "shotmark/core/imageCrop.hpp"

#include <cstring>
namespace shotmark::core 
{
// TODO(V4-1): 按 imageCrop.hpp 的约定和 tests/test_imageCrop.cpp 的用例，实现 cropSelection。
	CroppedImage cropSelection(const ImageView& source, const Rect& selection)
	{
		if(selection.left < 0 || selection.right > source.width || selection.top < 0 || selection.bottom > source.height)
			return CroppedImage{};
		if(source.pixels == nullptr || source.height <= 0 || source.width <= 0)
			return CroppedImage{};
		if(source.pitch < source.width * 4)
			return CroppedImage{};
		if(selection.right <= selection.left || selection.bottom <= selection.top)
			return CroppedImage{};
		
		CroppedImage out;
		int width = selection.right - selection.left;
		int height = selection.bottom - selection.top;
		out.pixels.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);
		for(int y = 0; y < height; ++y)
		{
			const unsigned char* src = source.pixels                                            
    			+ static_cast<std::size_t>(selection.top + y) * source.pitch
    			+ static_cast<std::size_t>(selection.left) * 4;
			unsigned char* dst = out.pixels.data() + static_cast<std::size_t>(y) * width * 4;
			std::memcpy(dst, src, static_cast<std::size_t>(width) * 4);
		}
		out.width = width;
		out.height = height;
		return out;
	}
}  // namespace shotmark::core
