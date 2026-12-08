// Windows: the window's DPI relative to 96 (SFML makes the process DPI-aware,
// so the window is already rendered at native resolution).
// Linux and others: 1 — set GC_UI_SCALE to scale the interface.

#include "app/DisplayScale.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace gc::detail {

float nativeDisplayScale([[maybe_unused]] const sf::WindowBase& window) {
#ifdef _WIN32
    if (const UINT dpi = GetDpiForWindow(window.getNativeHandle()); dpi != 0) {
        return static_cast<float>(dpi) / 96.0f;
    }
#endif
    return 1.0f;
}

}  // namespace gc::detail
