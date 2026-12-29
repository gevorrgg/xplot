// macOS: the window server knows whether any part of the window shows. Compiled with ARC.

#include "platform/WindowVisibility.hpp"

#include "platform/NativeWindow_macos.hpp"

namespace gc::platform {

bool is_window_visible(const sf::WindowBase& window) {
    @autoreleasepool {
        NSWindow* cocoa_window = platform::native_window(window);
        return cocoa_window == nil ||
               (cocoa_window.occlusionState & NSWindowOcclusionStateVisible) != 0;
    }
}

}  // namespace gc::platform
