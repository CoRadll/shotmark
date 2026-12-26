#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace shotmark::core {

// 修饰键位标志。core 不 include 平台头，不复用 Win32 的 MOD_* 常量。
inline constexpr unsigned kModCtrl  = 1u << 0;
inline constexpr unsigned kModShift = 1u << 1;
inline constexpr unsigned kModAlt   = 1u << 2;
inline constexpr unsigned kModWin   = 1u << 3;

struct Hotkey {
	unsigned modifiers = 0;
	unsigned vk = 0;
	friend bool operator==(const Hotkey&, const Hotkey&) = default;
};

// 解析 "Ctrl+Alt+G" 这类字符串；非法输入返回 std::nullopt。
// 规则：'+' 分段、大小写不敏感、空白从宽（删除所有空白字符，不止首尾）；修饰键 Ctrl/Shift/Alt/Win；
// 主键 A-Z、0-9、F1-F12；至少 1 个、最多 2 个修饰键（总按键数最多 3 个）；
// 重复修饰键、未知段、空段、缺主键、主键不在最后 → nullopt。
// vk 是 Win32 虚拟键码：A-Z 取大写 ASCII、0-9 取 ASCII、F1-F12 = 0x70..0x7B。
std::optional<Hotkey> parseHotkey(std::string_view text);

// 按规范格式输出，如 "Ctrl+Alt+G"（修饰键顺序 Ctrl、Shift、Alt、Win）。
std::string formatHotkey(const Hotkey& hotkey);

}  // namespace shotmark::core
