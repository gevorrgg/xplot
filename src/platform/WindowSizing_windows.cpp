// Windows: the process is DPI-aware, so windows are sized in pixels and stay
// that size on a display with another scale unless the app resizes them.

#include "platform/WindowSizing.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cmath>

namespace gc::platform::detail {
namespace {

/// The monitor's area without the taskbar; empty if it cannot be read.
RECT workArea(HWND window) {
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &info);
    return info.rcWork;
}

}  // namespace

sf::Vector2u usableScreenSize(const sf::WindowBase& window) {
    const RECT area = workArea(window.getNativeHandle());
    return {static_cast<unsigned>(area.right - area.left), static_cast<unsigned>(area.bottom - area.top)};
}

void centerWindow(sf::WindowBase& window) {
    const HWND native = window.getNativeHandle();
    const RECT area = workArea(native);
    RECT frame{};
    if (area.right == area.left || !GetWindowRect(native, &frame)) return;
    SetWindowPos(native, nullptr, (area.left + area.right - (frame.right - frame.left)) / 2,
                 (area.top + area.bottom - (frame.bottom - frame.top)) / 2, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void setMinimumSize(sf::WindowBase& window, sf::Vector2u pixels, float) { window.setMinimumSize(pixels); }

void enlargeWindow(sf::WindowBase& window, float factor) {
    const HWND native = window.getNativeHandle();
    RECT frame{};
    if (IsZoomed(native) || IsIconic(native) || !GetWindowRect(native, &frame)) return;
    // Around the middle, which is on the new monitor: from a corner, the
    // window could shrink back onto the old one and change its scale again.
    const int width = static_cast<int>(std::lround(static_cast<float>(frame.right - frame.left) * factor));
    const int height = static_cast<int>(std::lround(static_cast<float>(frame.bottom - frame.top) * factor));
    SetWindowPos(native, nullptr, (frame.left + frame.right - width) / 2, (frame.top + frame.bottom - height) / 2,
                 width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

}  // namespace gc::platform::detail
