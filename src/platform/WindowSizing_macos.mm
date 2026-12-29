// macOS: AppKit sizes windows in points and keeps that size on every display. Compiled with ARC.

#include "platform/WindowSizing.hpp"

#include "platform/NativeWindow_macos.hpp"

namespace gc::platform::detail {

sf::Vector2u usable_screen_size(const sf::WindowBase& window) {
    @autoreleasepool {
        NSScreen* screen = platform::screen_of(platform::native_window(window));
        const NSSize size = screen.visibleFrame.size;
        const CGFloat scale = screen.backingScaleFactor;
        return {static_cast<unsigned>(size.width * scale), static_cast<unsigned>(size.height * scale)};
    }
}

void center_window(sf::WindowBase& window) {
    @autoreleasepool {
        [platform::native_window(window) center];
    }
}

void set_minimum_size(sf::WindowBase& window, sf::Vector2u pixels, float scale) {
    window.setMinimumSize(sf::Vector2u(sf::Vector2f(pixels) / scale));  // SFML passes it on as points
}

void enlarge_window(sf::WindowBase&, float) {}  // the system has done it

}  // namespace gc::platform::detail
