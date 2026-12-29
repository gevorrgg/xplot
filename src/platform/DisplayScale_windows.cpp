// Windows: the window's DPI relative to 96. SFML makes the process DPI-aware,
// so the window is already rendered at native resolution.

#include "platform/DisplayScale.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace gc::platform::detail {

float native_display_scale(const sf::WindowBase& window) {
    const UINT dpi = GetDpiForWindow(window.getNativeHandle());
    return dpi != 0 ? static_cast<float>(dpi) / 96.0f : 1.0f;
}

}  // namespace gc::platform::detail
