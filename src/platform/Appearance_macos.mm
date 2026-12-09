// macOS: sidebars are inset, rounded panels the content shows through.

#include "platform/Appearance.hpp"

#include "platform/NativeWindow_macos.hpp"

namespace gc::platform {

bool prefersFloatingSidebar() { return true; }

const char* shortcutModifierName() { return "Cmd"; }

bool systemPrefersDark() {
    @autoreleasepool {
        // The application's appearance follows the system's unless set (only
        // the window's is): it changes as soon as the user switches, also
        // when Auto switches at sunset.
        if (NSApp == nil) return false;
        NSAppearanceName match = [[NSApp effectiveAppearance]
            bestMatchFromAppearancesWithNames:@[ NSAppearanceNameAqua, NSAppearanceNameDarkAqua ]];
        return [match isEqualToString:NSAppearanceNameDarkAqua];
    }
}

void setDarkTitleBar(sf::WindowBase& window, bool dark) {
    @autoreleasepool {
        NSWindow* native = nativeWindow(window);
        if (native == nil) return;
        native.appearance = [NSAppearance appearanceNamed:dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
    }
}

TitleBar extendIntoTitleBar(sf::WindowBase& window) {
    @autoreleasepool {
        NSWindow* native = nativeWindow(window);
        if (native == nil) return {};
        native.styleMask |= NSWindowStyleMaskFullSizeContentView;
        native.titlebarAppearsTransparent = YES;
        native.titleVisibility = NSWindowTitleHidden;  // the sidebar's header names the app
        // An empty toolbar in the unified style moves the window buttons in
        // from the corner, evenly (19 points each way), as in System Settings.
        native.toolbar = [[NSToolbar alloc] initWithIdentifier:@"XPlotTitleBar"];
        native.toolbarStyle = NSWindowToolbarStyleUnified;
        [native layoutIfNeeded];
        // The OpenGL surface must follow the content view, now grown by the
        // title bar's height. (SFML draws through NSOpenGLContext, deprecated
        // in favour of Metal but still the only OpenGL path.)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        [[NSOpenGLContext currentContext] update];
#pragma clang diagnostic pop
        const CGFloat scale = native.backingScaleFactor;
        const CGFloat windowHeight = NSHeight(native.frame);
        TitleBar bar;
        bar.height = static_cast<float>((windowHeight - NSHeight(native.contentLayoutRect)) * scale);

        // The three buttons' union, from the top left, in pixels.
        NSRect buttons = NSZeroRect;
        for (const NSWindowButton kind : {NSWindowCloseButton, NSWindowMiniaturizeButton, NSWindowZoomButton}) {
            if (NSButton* button = [native standardWindowButton:kind]) {
                buttons = NSUnionRect(buttons, [button convertRect:button.bounds toView:nil]);
            }
        }
        bar.windowButtons = {{static_cast<float>(NSMinX(buttons) * scale),
                              static_cast<float>((windowHeight - NSMaxY(buttons)) * scale)},
                             {static_cast<float>(NSWidth(buttons) * scale), static_cast<float>(NSHeight(buttons) * scale)}};
        return bar;
    }
}

void dragWindow(sf::WindowBase& window) {
    @autoreleasepool {
        NSWindow* native = nativeWindow(window);
        if (native == nil) return;
        NSEvent* event = [NSApp currentEvent];
        const bool pressed = event != nil && event.type == NSEventTypeLeftMouseDown && event.window == native;

        if (pressed && event.clickCount == 2) {
            // As a double click on a title bar: Desktop & Dock → "Double-click
            // a window's title bar to" zoom (the default), minimise, or nothing.
            NSString* action = [[NSUserDefaults standardUserDefaults] stringForKey:@"AppleActionOnDoubleClick"];
            if ([action isEqualToString:@"Minimize"]) {
                [native performMiniaturize:nil];
            } else if (![action isEqualToString:@"None"]) {
                [native performZoom:nil];
            }
            return;
        }

        // The press SFML reported may no longer be the current event; a
        // fresh one at the mouse serves the drag as well.
        if (!pressed) {
            event = [NSEvent mouseEventWithType:NSEventTypeLeftMouseDown
                                       location:[native mouseLocationOutsideOfEventStream]
                                  modifierFlags:0
                                      timestamp:[[NSProcessInfo processInfo] systemUptime]
                                   windowNumber:native.windowNumber
                                        context:nil
                                    eventNumber:0
                                     clickCount:1
                                       pressure:1.0f];
        }
        [native performWindowDragWithEvent:event];
    }
}

}  // namespace gc::platform
