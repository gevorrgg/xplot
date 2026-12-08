// macOS: the window's backing scale factor (2 on Retina and scaled 4K). Compiled with ARC.

#include "platform/DisplayScale.hpp"
#include "platform/NativeWindow_macos.hpp"

namespace gc::platform::detail {

float nativeDisplayScale(const sf::WindowBase& window) {
    NSWindow* nsWindow = nativeWindow(window);
    NSScreen* screen = nsWindow.screen != nil ? nsWindow.screen : NSScreen.mainScreen;
    return static_cast<float>(screen.backingScaleFactor);
}

}  // namespace gc::platform::detail
