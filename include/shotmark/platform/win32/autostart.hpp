#pragma once

namespace shotmark::platform::win32 {

// 同步 HKCU\Software\Microsoft\Windows\CurrentVersion\Run 的 Shotmark 值：
// true 写入带引号的当前 exe 全路径（已存在则校正），false 删除该值。
void syncAutostart(bool enable);

}  // namespace shotmark::platform::win32
