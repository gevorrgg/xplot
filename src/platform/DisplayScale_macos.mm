// macOS: the window's backing scale factor (2 on Retina and scaled 4K). Compiled with ARC.

#include "platform/DisplayScale.hpp"
#include "platform/NativeWindow_macos.hpp"

namespace gc::platform {
namespace {

NSScreen* screenOf(NSWindow* window) { return window.screen != nil ? window.screen : NSScreen.mainScreen; }

}  // namespace

float detail::nativeDisplayScale(const sf::WindowBase& window) {
    @autoreleasepool {
        return static_cast<float>(screenOf(nativeWindow(window)).backingScaleFactor);
    }
}

sf::Vector2u usableScreenSize(const sf::WindowBase& window) {
    @autoreleasepool {
        NSScreen* screen = screenOf(nativeWindow(window));
        const CGFloat scale = screen.backingScaleFactor;
        return {static_cast<unsigned>(NSWidth(screen.visibleFrame) * scale),
                static_cast<unsigned>(NSHeight(screen.visibleFrame) * scale)};
    }
}

void centerWindow(sf::WindowBase& window) {
    @autoreleasepool {
        [nativeWindow(window) center];
    }
}

void rescaleWindow(sf::WindowBase&, float) {}

bool minimumSizeIsInPoints() { return true; }

}  // namespace gc::platform
