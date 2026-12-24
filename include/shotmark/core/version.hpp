#pragma once

namespace shotmark::core {

// 返回版本号字符串，格式 "major.minor.patch"。
//
// 这个函数是模板的占位内容，存在的目的是让 core 库、主程序、测试
// 三段结构都有真实代码走通，复制出来 `build.bat test` 就能编译和通过。
// 项目有自己的内容之后可以直接删掉，记得同步清理三处引用：
//   - src/core/version.cpp
//   - tests/test_version.cpp
//   - CMakeLists.txt 里对应的源文件列表
const char* versionString();

}  // namespace shotmark::core
