#include "app/language.hpp"

namespace languageosd {
namespace {

static std::wstring GetLanguageShort(LANGID lid) {
    wchar_t buf[16] = {};
    if (lid == 0) return L"??";
    if (GetLocaleInfoW(lid, LOCALE_SISO639LANGNAME, buf, 16) == 0) return L"??";
    for (auto& c : buf) if (c >= L'a' && c <= L'z') c = static_cast<wchar_t>(c - 32);
    return buf;
}

static std::wstring GetLanguageFull(LANGID lid) {
    wchar_t buf[128] = {};
    if (lid == 0) return L"Unknown";
    if (GetLocaleInfoW(lid, LOCALE_SNATIVELANGNAME, buf, 128) == 0) {
        if (GetLocaleInfoW(lid, LOCALE_SLANGUAGE, buf, 128) == 0) return L"Unknown";
    }
    return buf;
}

} // namespace

std::wstring BuildText(HKL hkl) {
    if (!hkl) return L"Unknown language";
    LANGID lid = LOWORD(reinterpret_cast<UINT_PTR>(hkl));
    std::wstring code = GetLanguageShort(lid);
    std::wstring full = GetLanguageFull(lid);
    if (code == L"??" && full == L"Unknown") return L"Unknown language";
    return code + L"  " + full;
}

ForegroundInfo GetForegroundInfo() {
    ForegroundInfo info;
    info.hwnd = GetForegroundWindow();
    if (!info.hwnd) return info;
    info.tid = GetWindowThreadProcessId(info.hwnd, nullptr);
    info.hkl = GetKeyboardLayout(info.tid);
    if (!info.hkl) info.hkl = GetKeyboardLayout(0);
    return info;
}

} // namespace languageosd
