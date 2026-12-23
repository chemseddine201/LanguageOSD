#pragma once

#include "app/platform.hpp"

namespace languageosd {

// Registers the swatch, slider and position-picker window classes.
void RegisterUiClasses();

// Resets per-control transient state (slider capture, picker hover) when the
// settings window is rebuilt.
void ResetCustomControlState();

} // namespace languageosd
