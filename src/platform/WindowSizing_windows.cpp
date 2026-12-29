// Windows: the process is DPI-aware, so windows are sized in pixels and stay
// that size on a display with another scale unless the app resizes them.

#include "platform/WindowSizing.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cmath>

namespace gc::platform::detail {
namespace {

RECT work_area(HWND window);

}  // namespace

sf::Vector2u usable_screen_size(const sf::WindowBase& window) {
    const RECT screen_area = work_area(window.getNativeHandle());
    return {static_cast<unsigned>(screen_area.right - screen_area.left),
            static_cast<unsigned>(screen_area.bottom - screen_area.top)};
}

void center_window(sf::WindowBase& window) {
    const HWND window_handle = window.getNativeHandle();
    const RECT screen_area = work_area(window_handle);
    RECT window_frame{};
    if (screen_area.right == screen_area.left || !GetWindowRect(window_handle, &window_frame))
        return;
    SetWindowPos(
        window_handle, nullptr,
        (screen_area.left + screen_area.right - (window_frame.right - window_frame.left)) / 2,
        (screen_area.top + screen_area.bottom - (window_frame.bottom - window_frame.top)) / 2, 0, 0,
        SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void set_minimum_size(sf::WindowBase& window, sf::Vector2u pixels, float) {
    window.setMinimumSize(pixels);
}

void enlarge_window(sf::WindowBase& window, float factor) {
    const HWND window_handle = window.getNativeHandle();
    RECT window_frame{};
    if (IsZoomed(window_handle) || IsIconic(window_handle) ||
        !GetWindowRect(window_handle, &window_frame))
        return;
    // Around the middle, which is on the new monitor: from a corner, the
    // window could shrink back onto the old one and change its scale again.
    const int width = static_cast<int>(
        std::lround(static_cast<float>(window_frame.right - window_frame.left) * factor));
    const int height = static_cast<int>(
        std::lround(static_cast<float>(window_frame.bottom - window_frame.top) * factor));
    SetWindowPos(window_handle, nullptr, (window_frame.left + window_frame.right - width) / 2,
                 (window_frame.top + window_frame.bottom - height) / 2, width, height,
                 SWP_NOZORDER | SWP_NOACTIVATE);
}

namespace {

/// The monitor's area without the taskbar; empty if it cannot be read.
RECT work_area(HWND window) {
    MONITORINFO monitor_info{};
    monitor_info.cbSize = sizeof(monitor_info);
    GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor_info);
    return monitor_info.rcWork;
}

}  // namespace
}  // namespace gc::platform::detail
