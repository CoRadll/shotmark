#include <windows.h>

#include "shotmark/platform/win32/app.hpp"

int main()
{
	return shotmark::platform::win32::runApp(GetModuleHandleW(nullptr));
}
