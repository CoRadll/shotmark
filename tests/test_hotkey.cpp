#include <catch_amalgamated.hpp>

#include "shotmark/core/hotkey.hpp"

namespace {

using shotmark::core::Hotkey;

// Catch2 的 REQUIRE 是宏，表达式里不能直接写 Hotkey{a, b} 的花括号逗号，包一层函数。
Hotkey expectedHotkey(unsigned modifiers, unsigned vk)
{
	return Hotkey{modifiers, vk};
}

}  // namespace

TEST_CASE("parseHotkey: 基本组合", "[hotkey]")
{
	using namespace shotmark::core;
	REQUIRE(parseHotkey("Ctrl+Alt+G") == expectedHotkey(kModCtrl | kModAlt, 'G'));
	REQUIRE(parseHotkey("Ctrl+G") == expectedHotkey(kModCtrl, 'G'));
	REQUIRE(parseHotkey("Shift+G") == expectedHotkey(kModShift, 'G'));
	REQUIRE(parseHotkey("Alt+F1") == expectedHotkey(kModAlt, 0x70));
	REQUIRE(parseHotkey("Win+0") == expectedHotkey(kModWin, '0'));
	REQUIRE(parseHotkey("Ctrl+Shift+G") == expectedHotkey(kModCtrl | kModShift, 'G'));
	REQUIRE(parseHotkey("Alt+Win+F5") == expectedHotkey(kModAlt | kModWin, 0x74));
	REQUIRE(parseHotkey("Ctrl+Shift+F12") == expectedHotkey(kModCtrl | kModShift, 0x7B));
}

TEST_CASE("parseHotkey: 大小写与空白", "[hotkey]")
{
	using namespace shotmark::core;
	const Hotkey expected = expectedHotkey(kModCtrl | kModAlt, 'G');
	REQUIRE(parseHotkey("CTRL+ALT+G") == expected);
	REQUIRE(parseHotkey("ctrl+alt+g") == expected);
	REQUIRE(parseHotkey("  ctrl + alt + g  ") == expected);
	// 空白从宽：删除所有空白字符（见 DECISIONS A3）
	REQUIRE(parseHotkey("C t r l+Alt+G") == expected);
}

TEST_CASE("parseHotkey: 主键范围", "[hotkey]")
{
	using namespace shotmark::core;
	REQUIRE(parseHotkey("Ctrl+A") == expectedHotkey(kModCtrl, 'A'));
	REQUIRE(parseHotkey("Ctrl+Z") == expectedHotkey(kModCtrl, 'Z'));
	REQUIRE(parseHotkey("Ctrl+0") == expectedHotkey(kModCtrl, '0'));
	REQUIRE(parseHotkey("Ctrl+9") == expectedHotkey(kModCtrl, '9'));
	REQUIRE(parseHotkey("Ctrl+F1") == expectedHotkey(kModCtrl, 0x70));
	REQUIRE(parseHotkey("Ctrl+F9") == expectedHotkey(kModCtrl, 0x78));
	REQUIRE(parseHotkey("Ctrl+F10") == expectedHotkey(kModCtrl, 0x79));
	REQUIRE(parseHotkey("Ctrl+F12") == expectedHotkey(kModCtrl, 0x7B));
	REQUIRE(!parseHotkey("Ctrl+GG").has_value());
	REQUIRE(!parseHotkey("Ctrl+!").has_value());
	REQUIRE(!parseHotkey("Ctrl+A1").has_value());
}

TEST_CASE("parseHotkey: 拒绝非法 F 键", "[hotkey]")
{
	using namespace shotmark::core;
	REQUIRE(!parseHotkey("Ctrl+F0").has_value());
	REQUIRE(!parseHotkey("Ctrl+F00").has_value());
	REQUIRE(!parseHotkey("Ctrl+F01").has_value());
	REQUIRE(!parseHotkey("Ctrl+F13").has_value());
	REQUIRE(!parseHotkey("Ctrl+F1A").has_value());
	REQUIRE(!parseHotkey("Ctrl+F/;").has_value());
	REQUIRE(!parseHotkey("Ctrl+F123").has_value());
}

TEST_CASE("parseHotkey: 拒绝重复修饰键", "[hotkey]")
{
	using namespace shotmark::core;
	REQUIRE(!parseHotkey("Ctrl+Ctrl+G").has_value());
	REQUIRE(!parseHotkey("Alt+Alt+G").has_value());
	REQUIRE(!parseHotkey("Shift+Shift+G").has_value());
	REQUIRE(!parseHotkey("Win+Win+G").has_value());
	REQUIRE(!parseHotkey("Alt+Ctrl+Alt+G").has_value());
}

TEST_CASE("parseHotkey: 拒绝结构非法输入", "[hotkey]")
{
	using namespace shotmark::core;
	REQUIRE(!parseHotkey("").has_value());
	REQUIRE(!parseHotkey("   ").has_value());
	REQUIRE(!parseHotkey("G").has_value());
	REQUIRE(!parseHotkey("F1").has_value());
	REQUIRE(!parseHotkey("Ctrl").has_value());
	REQUIRE(!parseHotkey("Ctrl+").has_value());
	REQUIRE(!parseHotkey("Ctrl+Alt").has_value());
	REQUIRE(!parseHotkey("+G").has_value());
	REQUIRE(!parseHotkey("Ctrl++G").has_value());
	REQUIRE(!parseHotkey("Ctrl+ +G").has_value());
	REQUIRE(!parseHotkey("Foo+G").has_value());
	REQUIRE(!parseHotkey("Control+G").has_value());
	REQUIRE(!parseHotkey("Ctrl+G+H").has_value());
	REQUIRE(!parseHotkey("Ctrl+Alt+G+").has_value());
	REQUIRE(!parseHotkey("Ctrl+Shift+Alt+G").has_value());  // 最多 3 个键
}

TEST_CASE("formatHotkey: 规范格式与固定顺序", "[hotkey]")
{
	using namespace shotmark::core;
	REQUIRE(formatHotkey(expectedHotkey(kModCtrl | kModAlt, 'G')) == "Ctrl+Alt+G");
	REQUIRE(formatHotkey(expectedHotkey(kModShift, 0x74)) == "Shift+F5");
	REQUIRE(formatHotkey(expectedHotkey(kModWin | kModAlt, 'G')) == "Alt+Win+G");
	REQUIRE(formatHotkey(expectedHotkey(kModWin | kModCtrl, 'G')) == "Ctrl+Win+G");
	REQUIRE(formatHotkey(expectedHotkey(kModAlt | kModShift, '0')) == "Shift+Alt+0");
}

TEST_CASE("formatHotkey: 主键输出", "[hotkey]")
{
	using namespace shotmark::core;
	REQUIRE(formatHotkey(expectedHotkey(kModCtrl, 'A')) == "Ctrl+A");
	REQUIRE(formatHotkey(expectedHotkey(kModCtrl, 'Z')) == "Ctrl+Z");
	REQUIRE(formatHotkey(expectedHotkey(kModCtrl, '0')) == "Ctrl+0");
	REQUIRE(formatHotkey(expectedHotkey(kModCtrl, '9')) == "Ctrl+9");
	REQUIRE(formatHotkey(expectedHotkey(kModCtrl, 0x70)) == "Ctrl+F1");
	REQUIRE(formatHotkey(expectedHotkey(kModCtrl, 0x78)) == "Ctrl+F9");
	REQUIRE(formatHotkey(expectedHotkey(kModCtrl, 0x79)) == "Ctrl+F10");
	REQUIRE(formatHotkey(expectedHotkey(kModCtrl, 0x7B)) == "Ctrl+F12");
}

TEST_CASE("formatHotkey: 非法结构返回空串", "[hotkey]")
{
	using namespace shotmark::core;
	REQUIRE(formatHotkey(expectedHotkey(kModCtrl, 0x20)).empty());   // 空格不是合法主键
	REQUIRE(formatHotkey(expectedHotkey(kModCtrl, 'a')).empty());   // 小写不是 VK 码
	REQUIRE(formatHotkey(expectedHotkey(kModCtrl, 0x7C)).empty());  // 超出 F12
	REQUIRE(formatHotkey(expectedHotkey(kModCtrl, 0xFF)).empty());
	REQUIRE(formatHotkey(expectedHotkey(kModCtrl, 0)).empty());
	REQUIRE(formatHotkey(expectedHotkey(0x10u, 'G')).empty());      // 未知修饰键位
	REQUIRE(formatHotkey(expectedHotkey(kModCtrl | 0x10u, 'G')).empty());
}

TEST_CASE("formatHotkey: 与 parseHotkey 往返一致", "[hotkey]")
{
	using namespace shotmark::core;
	const std::string_view samples[] = {
		"Ctrl+G", "Ctrl+Alt+G", "Shift+F1", "Alt+Win+F12", "Win+0",
		"Ctrl+Shift+9", "Ctrl+Alt+Z", "Ctrl+F10",
	};
	for (std::string_view text : samples) {
		const auto parsed = parseHotkey(text);
		REQUIRE(parsed.has_value());
		if (parsed.has_value()) {
			REQUIRE(formatHotkey(*parsed) == text);
			REQUIRE(parseHotkey(formatHotkey(*parsed)) == parsed);
		}
	}
}
