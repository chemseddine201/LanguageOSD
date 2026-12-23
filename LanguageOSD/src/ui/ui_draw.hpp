#pragma once

#include "app/platform.hpp"
#include <objidl.h>
#include <gdiplus.h>

namespace languageosd {

void AddRoundRect(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& r, float radius);

} // namespace languageosd
