cmake_minimum_required(VERSION 3.28)

set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

project(shotmark LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 只加到自己写的 target 上，不污染 vendor 进来的第三方源码。
set(SHOTMARK_WARN_FLAGS /Zc:__cplusplus /permissive- /W4 /utf-8)

# 发布包只带 exe（DECISIONS B3）：MSVC 运行时静态链接（Release /MT、Debug /MTd），
# 这样 zip 里不需要再带 vcruntime / msvcp 等可再分发 DLL。
if (MSVC)
	set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ---------- core 静态库 ----------
add_library(shotmark_core STATIC
	src/core/annotation.cpp
	src/core/arrow.cpp
	src/core/imageCrop.cpp
	src/core/hotkey.cpp
	src/core/mosaic.cpp
	src/core/selection.cpp)

target_include_directories(shotmark_core PUBLIC include)

if (MSVC)
	target_compile_options(shotmark_core PRIVATE ${SHOTMARK_WARN_FLAGS})
endif()

# ---------- 主程序 ----------
add_executable(shotmark
	src/main.cpp
	src/platform/win32/app.cpp
	src/platform/win32/annotationRenderer.cpp
	src/platform/win32/autostart.cpp
	src/platform/win32/clipboard.cpp
	src/platform/win32/config.cpp
	src/platform/win32/overlay.cpp
	src/platform/win32/pngEncoder.cpp
	src/platform/win32/saveDialog.cpp
	src/platform/win32/screenCapture.cpp
	src/platform/win32/singleInstance.cpp
	src/platform/win32/window.cpp
	src/platform/win32/windowPicker.cpp)

target_link_libraries(shotmark PRIVATE
	shotmark_core
	user32 gdi32
	shell32 ole32    # config: SHGetKnownFolderPath / CoTaskMemFree
	advapi32         # autostart: HKCU Run 注册表读写
	d2d1             # V2: Direct2D 覆盖层绘制
	dwrite           # V3: 选区尺寸提示文字
	windowscodecs    # V4: WIC 编码 PNG
	d3d11 dxgi       # V2: DXGI Desktop Duplication 抓屏（GDI 作回退）
	dwmapi)          # M4: 窗口点选（DWM 扩展帧边界 / cloaked 过滤）

if (WIN32)
	# UNICODE/_UNICODE：宽字符 Win32 API；NOMINMAX：避免 windows.h 的 min/max 宏；
	# WINVER/_WIN32_WINNT：SetProcessDpiAwarenessContext 与 Per-Monitor V2 宏需要 Win10 声明。
	target_compile_definitions(shotmark PRIVATE
		UNICODE _UNICODE NOMINMAX
		WINVER=0x0A00 _WIN32_WINNT=0x0A00)
endif()

if (MSVC)
	target_compile_options(shotmark PRIVATE ${SHOTMARK_WARN_FLAGS})
	# GUI 子系统：双击启动不弹控制台；入口仍是 main（需要 /ENTRY:mainCRTStartup）。
	target_link_options(shotmark PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
endif()

# ---------- 测试 ----------
add_executable(shotmark_tests
	external/catch2/catch_amalgamated.cpp
	tests/test_annotation.cpp
	tests/test_imageCrop.cpp
	tests/test_hotkey.cpp
	tests/test_selection.cpp)

target_include_directories(shotmark_tests PRIVATE external/catch2)
target_link_libraries(shotmark_tests PRIVATE shotmark_core)

if (MSVC)
	target_compile_options(shotmark_tests PRIVATE ${SHOTMARK_WARN_FLAGS})
endif()
