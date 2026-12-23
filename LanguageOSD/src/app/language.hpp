#pragma once

#include <string>
#include "app/platform.hpp"

namespace languageosd {

struct ForegroundInfo {
    HWND hwnd = nullptr;
    DWORD tid = 0;
    HKL hkl = nullptr;
};

std::wstring BuildText(HKL hkl);
ForegroundInfo GetForegroundInfo();

} // namespace languageosd
