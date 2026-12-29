// Windows: minimised or hidden.

#include "platform/WindowVisibility.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace gc::platform {

bool is_window_visible(const sf::WindowBase& window) {
    const HWND window_handle = window.getNativeHandle();
    return IsWindowVisible(window_handle) && !IsIconic(window_handle);
}

}  // namespace gc::platform
