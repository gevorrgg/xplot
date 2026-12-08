// macOS: the window's backing scale factor (2 on Retina and scaled 4K). Compiled with ARC.

#include "app/DisplayScale.hpp"

#import <AppKit/AppKit.h>

namespace gc::detail {

float nativeDisplayScale(const sf::WindowBase& window) {
    id handle = (__bridge id)window.getNativeHandle();
    NSWindow* nsWindow = nil;
    if ([handle isKindOfClass:[NSWindow class]]) nsWindow = handle;
    if ([handle isKindOfClass:[NSView class]]) nsWindow = [(NSView*)handle window];

    NSScreen* screen = nsWindow.screen != nil ? nsWindow.screen : NSScreen.mainScreen;
    return static_cast<float>(screen.backingScaleFactor);
}

}  // namespace gc::detail
