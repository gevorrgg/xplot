#pragma once

/// @file NativeWindow_macos.hpp
/// @brief The NSWindow behind an SFML window, and its screen (Objective-C++ only).

#include <SFML/Window/WindowBase.hpp>

#import <AppKit/AppKit.h>

namespace gc::platform {

/// SFML's native handle on macOS is an NSWindow* — or an NSView* for windows
/// created from an existing view. Returns nil if it is neither.
inline NSWindow* native_window(const sf::WindowBase& window) {
    id object = (__bridge id)window.getNativeHandle();
    if ([object isKindOfClass:[NSWindow class]]) return object;
    if ([object isKindOfClass:[NSView class]]) return [(NSView*)object window];
    return nil;
}

/// The screen @p window is on; the main one while it is on none.
inline NSScreen* screen_of(NSWindow* window) {
    return window.screen != nil ? window.screen : NSScreen.mainScreen;
}

}  // namespace gc::platform
