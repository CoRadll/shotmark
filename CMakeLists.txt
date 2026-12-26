cmake_minimum_required(VERSION 3.28)

set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

project(shotmark LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 只加到自己写的 target 上，不污染 vendor 进来的第三方源码。
set(SHOTMARK_WARN_FLAGS /Zc:__cplusplus /permissive- /W4 /utf-8)

# ---------- core 静态库 ----------
add_library(shotmark_core STATIC
	src/core/hotkey.cpp)

target_include_directories(shotmark_core PUBLIC include)

if (MSVC)
	target_compile_options(shotmark_core PRIVATE ${SHOTMARK_WARN_FLAGS})
endif()

# ---------- 主程序 ----------
add_executable(shotmark src/main.cpp)
target_link_libraries(shotmark PRIVATE shotmark_core)

if (WIN32)
	target_compile_definitions(shotmark PRIVATE UNICODE _UNICODE NOMINMAX)
endif()

if (MSVC)
	target_compile_options(shotmark PRIVATE ${SHOTMARK_WARN_FLAGS})
endif()

# ---------- 测试 ----------
add_executable(shotmark_tests
	external/catch2/catch_amalgamated.cpp
	tests/test_hotkey.cpp)

target_include_directories(shotmark_tests PRIVATE external/catch2)
target_link_libraries(shotmark_tests PRIVATE shotmark_core)

if (MSVC)
	target_compile_options(shotmark_tests PRIVATE ${SHOTMARK_WARN_FLAGS})
endif()
