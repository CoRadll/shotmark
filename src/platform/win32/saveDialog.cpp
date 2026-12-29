#include "shotmark/platform/win32/saveDialog.hpp"

#include <knownfolders.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wrl/client.h>

#include <cwchar>

namespace shotmark::platform::win32 {
namespace {

using Microsoft::WRL::ComPtr;

std::wstring formatHr(const wchar_t* what, HRESULT hr)
{
	wchar_t code[16]{};
	swprintf_s(code, L"%08X", static_cast<unsigned int>(hr));
	return std::wstring(what) + L"（HRESULT 0x" + code + L"）";
}

std::wstring makeDefaultFileName()
{
	SYSTEMTIME st{};
	GetLocalTime(&st);
	wchar_t buffer[64]{};
	swprintf_s(buffer, L"shotmark-%04u%02u%02u-%02u%02u%02u.png",
		st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
	return buffer;
}

}  // namespace

bool choosePngSavePath(HWND owner, std::wstring& path, bool& canceled, std::wstring& error)
{
	canceled = false;
	path.clear();

	ComPtr<IFileSaveDialog> dialog;
	HRESULT hr = CoCreateInstance(
		CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER,
		IID_PPV_ARGS(dialog.GetAddressOf()));
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：无法创建保存对话框", hr);
		return false;
	}

	COMDLG_FILTERSPEC fileTypes[] = {{L"PNG 图片", L"*.png"}};
	dialog->SetFileTypes(1, fileTypes);
	dialog->SetFileTypeIndex(1);
	dialog->SetDefaultExtension(L"png");
	dialog->SetTitle(L"保存截图");
	const std::wstring defaultName = makeDefaultFileName();
	dialog->SetFileName(defaultName.c_str());

	DWORD options = 0;
	if (SUCCEEDED(dialog->GetOptions(&options))) {
		dialog->SetOptions(
			options | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_OVERWRITEPROMPT | FOS_NOCHANGEDIR);
	}

	// 起始目录：系统「图片」文件夹（R2）；拿不到就退回系统默认。
	PWSTR picturesPath = nullptr;
	if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Pictures, KF_FLAG_DEFAULT, nullptr, &picturesPath))) {
		ComPtr<IShellItem> pictures;
		if (SUCCEEDED(SHCreateItemFromParsingName(
				picturesPath, nullptr, IID_PPV_ARGS(pictures.GetAddressOf())))) {
			dialog->SetDefaultFolder(pictures.Get());
		}
		CoTaskMemFree(picturesPath);
	}

	hr = dialog->Show(owner);
	if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
		canceled = true;
		return false;
	}
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：保存对话框出错", hr);
		return false;
	}

	ComPtr<IShellItem> result;
	hr = dialog->GetResult(result.GetAddressOf());
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：无法取得保存路径", hr);
		return false;
	}
	PWSTR filePath = nullptr;
	hr = result->GetDisplayName(SIGDN_FILESYSPATH, &filePath);
	if (FAILED(hr)) {
		error = formatHr(L"保存失败：无法取得保存路径", hr);
		return false;
	}
	path = filePath;
	CoTaskMemFree(filePath);
	return true;
}

}  // namespace shotmark::platform::win32
