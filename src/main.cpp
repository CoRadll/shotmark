#include <cstdio>

#include "shotmark/core/version.hpp"

// 主程序调用一次 core 里的函数，用来验证 include 路径和库链接是正确的。
// 如果这行编不过或者链接报找不到 versionString，
// 说明 CMakeLists.txt 里的 target_link_libraries 或 target_include_directories 配错了。
int main()
{
	std::printf("hello, shotmark %s\n", shotmark::core::versionString());
	return 0;
}
