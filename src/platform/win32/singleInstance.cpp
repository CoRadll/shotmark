#include "shotmark/platform/win32/singleInstance.hpp"

namespace shotmark::platform::win32 {

SingleInstance::SingleInstance()
{
	mutex_ = CreateMutexW(nullptr, FALSE, L"Global\\Shotmark.SingleInstance");
	if (mutex_ == nullptr) {
		return;
	}
	acquired_ = (GetLastError() != ERROR_ALREADY_EXISTS);
}

SingleInstance::~SingleInstance()
{
	if (mutex_ != nullptr) {
		CloseHandle(mutex_);
	}
}

}  // namespace shotmark::platform::win32
