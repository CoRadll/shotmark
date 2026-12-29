#pragma once

#include <windows.h>

#include <string>

namespace shotmark::platform::win32 {

// 弹系统「另存为」对话框选 PNG 保存路径（R2）：默认文件名 shotmark-yyyyMMdd-HHmmss.png，
// 起始目录系统「图片」文件夹，仅 PNG 一种类型。
// 返回 true = 取得 path；返回 false 时 canceled=true 表示用户取消，否则 error 里是失败信息。
bool choosePngSavePath(HWND owner, std::wstring& path, bool& canceled, std::wstring& error);

}  // namespace shotmark::platform::win32
