// macOS: the window's backing scale factor (2 on Retina and scaled 4K). Compiled with ARC.

#include "platform/DisplayScale.hpp"
#include "platform/NativeWindow_macos.hpp"

namespace gc::platform::detail {

float native_display_scale(const sf::WindowBase& window) {
    @autoreleasepool {
        return static_cast<float>(
            platform::screen_of(platform::native_window(window)).backingScaleFactor);
    }
}

}  // namespace gc::platform::detail
