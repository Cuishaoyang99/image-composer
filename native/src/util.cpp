#include "common.h"
#include <windows.h>

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    const int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(len - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, out.data(), len);
    return out;
}

std::string WideToUtf8(const std::wstring& s) {
    if (s.empty()) return {};
    const int len = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(len - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, out.data(), len, nullptr, nullptr);
    return out;
}

void ShowError(HWND owner, const std::wstring& msg) {
    MessageBoxW(owner, msg.c_str(), L"提示", MB_OK | MB_ICONWARNING);
}

void ShowInfo(HWND owner, const std::wstring& msg) {
    MessageBoxW(owner, msg.c_str(), L"完成", MB_OK | MB_ICONINFORMATION);
}
