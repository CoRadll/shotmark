#include "shotmark/platform/win32/config.hpp"

namespace shotmark::platform::win32 {

Config loadConfig()
{
	// V1 临时实现：无条件返回默认配置。真实读取 config.ini 之后再做。
	return Config{};
}

}  // namespace shotmark::platform::win32
