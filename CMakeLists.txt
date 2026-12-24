cmake_minimum_required(VERSION 3.28)

# 当前不用 C++ 模块，关掉模块扫描能省一次 configure 的文件扫描开销。
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# 只声明 CXX。以后要 vendor 用 C 写的第三方库（例如 SQLite 的 amalgamation）时，
# 这行必须改成 project(shotmark LANGUAGES C CXX)，否则 .c 文件不会被编译，
# 链接时报找不到符号。
project(shotmark LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------- 编译选项 ----------
# 统一放在变量里，但不用 add_compile_options()。
# 原因是 add_compile_options 会作用于所有 target，包括以后 vendor 进来的第三方源码：
# sqlite3.c 那种文件加上 /W4 会产生成百上千条警告，把自己代码的警告完全淹掉，
# 而且第三方代码的警告本来也不该自己去修。
# 所以这些选项逐个加到自己写的 target 上，第三方库各自单独设置。
set(SHOTMARK_WARN_FLAGS /Zc:__cplusplus /permissive- /W4 /utf-8)
# /Zc:__cplusplus  让 __cplusplus 报告真实标准版本。不加时 MSVC 永远报 199711，
#                  C++20 的条件编译判断会全部走错分支。
# /permissive-    按标准编译，不启用 MSVC 的宽松扩展。
# /W4             最高级别警告。
# /utf-8          按 UTF-8 读源码，中文注释和字符串不会触发 C4819。

# ---------- core 静态库 ----------
# 核心逻辑单独编成静态库，而不是直接塞进 exe，原因是：
# 主程序和测试都要用这些代码。如果直接把 .cpp 分别加进两个可执行目标，
# 同一个文件会被编译两次，测试跑的是自己那一份拷贝，
# 和主程序实际链接进去的那份不是同一个二进制，测试等于没测到真实代码。
# 抽成库之后两边链接同一份产物。
#
# 【加新文件】把 .cpp 加到下面的列表里，头文件不用列。
# 【加子目录】保持和 include/、src/ 同构，路径写全（例如 src/core/xxx.cpp）。
add_library(shotmark_core STATIC
	src/core/version.cpp)

# PUBLIC 而不是 PRIVATE：链接这个库的目标会自动获得 include 路径，
# 不用在 exe 和 tests 里各写一遍 target_include_directories。
target_include_directories(shotmark_core PUBLIC include)

if (MSVC)
	target_compile_options(shotmark_core PRIVATE ${SHOTMARK_WARN_FLAGS})
endif()

# ---------- 主程序 ----------
add_executable(shotmark src/main.cpp)
target_link_libraries(shotmark PRIVATE shotmark_core)

if (WIN32)
	# UNICODE/_UNICODE：不定义这两个宏，Win32 的 TCHAR 系列会展开成 ANSI 版本。
	# 例如 IDC_ARROW 会变成 MAKEINTRESOURCEA(32512)，
	# 而 LoadCursorW 要的是宽字符资源，类型对不上，编译直接报错。
	#
	# NOMINMAX：windows.h 默认 #define min(a,b) / max(a,b)，会把 std::min/std::max
	# 展开成非法表达式（C2589 "(": "::" 右边的非法标记）。这里统一关掉，
	# 省得每个源文件开头写一遍 #define NOMINMAX。
	#
	# 注意：这两个宏只有 Win32 target 需要。以后拆出 platform 库时，那个 target 也要加。
	target_compile_definitions(shotmark PRIVATE UNICODE _UNICODE NOMINMAX)
endif()

if (MSVC)
	target_compile_options(shotmark PRIVATE ${SHOTMARK_WARN_FLAGS})
endif()

# ---------- 测试 ----------
# Catch2 用 amalgamated 版本（一个 .hpp + 一个 .cpp），vendor 在 external/catch2。
# 好处是不用包管理器、不联网、版本由仓库锁定。
# 注意 catch_amalgamated.cpp 必须作为源文件编进测试目标，不能只 include 头文件，
# 否则链接时报一大堆未定义符号。
#
# 【加新测试文件】加到下面的列表里，命名建议 test_<被测模块>.cpp。
add_executable(shotmark_tests
	external/catch2/catch_amalgamated.cpp
	tests/test_version.cpp)

target_include_directories(shotmark_tests PRIVATE external/catch2)
target_link_libraries(shotmark_tests PRIVATE shotmark_core)

if (MSVC)
	target_compile_options(shotmark_tests PRIVATE ${SHOTMARK_WARN_FLAGS})
endif()
