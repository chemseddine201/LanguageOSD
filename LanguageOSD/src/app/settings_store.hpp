#pragma once

#include "app/settings_types.hpp"

namespace languageosd {

void SaveSettings(const Settings& settings);
void LoadSettings(Settings& settings);

} // namespace languageosd
