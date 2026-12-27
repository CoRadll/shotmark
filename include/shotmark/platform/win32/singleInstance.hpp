#pragma once

#include <windows.h>

namespace shotmark::platform::win32 {

// 命名互斥体实现的单实例守卫：构造时尝试创建，已有实例时 acquired() 为 false。
class SingleInstance {
public:
	SingleInstance();
	~SingleInstance();
	SingleInstance(const SingleInstance&) = delete;
	SingleInstance& operator=(const SingleInstance&) = delete;

	bool acquired() const noexcept { return acquired_; }

private:
	HANDLE mutex_ = nullptr;
	bool acquired_ = false;
};

}  // namespace shotmark::platform::win32
