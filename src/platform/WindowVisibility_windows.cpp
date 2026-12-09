// Windows: minimised or hidden.

#include "platform/WindowVisibility.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace gc::platform {

bool isWindowVisible(const sf::WindowBase& window) {
    const HWND native = window.getNativeHandle();
    return IsWindowVisible(native) && !IsIconic(native);
}

}  // namespace gc::platform
