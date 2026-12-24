#include <catch_amalgamated.hpp>

#include "shotmark/core/version.hpp"

// 这个用例的作用是验证测试链路本身是通的：
// 测试工程能编译、能链接 core 静态库、能被执行（本地和 CI 都跑）。
// 有自己的用例之后可以删掉，在那之前它保证模板复制出来是可用的。
TEST_CASE("versionString 返回非空版本号")
{
	const char* v = shotmark::core::versionString();
	REQUIRE(v != nullptr);
	REQUIRE(v[0] != '\0');
}
