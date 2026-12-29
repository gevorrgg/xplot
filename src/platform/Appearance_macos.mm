// macOS: sidebars are inset, rounded panels the content shows through.

#include "platform/Appearance.hpp"

#include "platform/NativeWindow_macos.hpp"

#include <algorithm>

namespace gc::platform {
namespace {

/// Makes the OpenGL surface follow its view after the view changed size
/// without a resize (SFML draws through NSOpenGLContext, deprecated in
/// favour of Metal but still the only OpenGL path).
void updateOpenGLSurface() {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    [[NSOpenGLContext currentContext] update];
#pragma clang diagnostic pop
}

/// The window's close, minimise and zoom buttons.
NSArray<NSButton*>* windowButtons(NSWindow* window) {
    NSMutableArray<NSButton*>* buttons = [NSMutableArray array];
    for (const NSWindowButton kind : {NSWindowCloseButton, NSWindowMiniaturizeButton, NSWindowZoomButton}) {
        NSButton* button = [window standardWindowButton:kind];
        if (button != nil) [buttons addObject:button];
    }
    return buttons;
}

/// Leaves nothing of the title bar but the window buttons. A transparent title
/// bar gets its background back in full screen, where it would be an opaque
/// strip over the top of the app. The system does that by unhiding the view,
/// the same one all along, so it is made clear once rather than hidden.
void clearTitleBarBackground(NSWindow* window) {
    NSArray<NSButton*>* buttons = windowButtons(window);
    for (NSView* view in buttons.firstObject.superview.subviews) {
        if (![buttons containsObject:(NSButton*)view]) view.alphaValue = 0.0;
    }
}

}  // namespace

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

void setDarkTitleBar(sf::WindowBase& window, bool is_dark) {
    @autoreleasepool {
        NSWindow* native = nativeWindow(window);
        if (native == nil) return;
        native.appearance = [NSAppearance
            appearanceNamed:is_dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
    }
}

void extendIntoTitleBar(sf::WindowBase& window) {
    @autoreleasepool {
        NSWindow* native = nativeWindow(window);
        if (native == nil) return;
        native.styleMask |= NSWindowStyleMaskFullSizeContentView;
        native.titlebarAppearsTransparent = YES;
        native.titleVisibility = NSWindowTitleHidden;  // the sidebar's header names the app
        // An empty toolbar in the unified style moves the window buttons in
        // from the corner, evenly (19 points each way), as in System Settings.
        native.toolbar = [[NSToolbar alloc] initWithIdentifier:@"XPlotTitleBar"];
        native.toolbarStyle = NSWindowToolbarStyleUnified;

        [native layoutIfNeeded];
        clearTitleBarBackground(native);
        updateOpenGLSurface();  // the content view grew by the title bar's height
    }
}

TitleBar measure_title_bar(const sf::WindowBase& window) {
    @autoreleasepool {
        NSWindow* native = nativeWindow(window);
        if (native == nil || (native.styleMask & NSWindowStyleMaskFullSizeContentView) == 0) return {};

        // The three buttons' union in the title bar. The bar is at the top of
        // its window, but as the window enters full screen it is for a moment
        // elsewhere: measured from the bar, the buttons stay in their place.
        NSArray<NSButton*>* buttons = windowButtons(native);
        NSView* strip = buttons.firstObject.superview;
        NSRect united = NSZeroRect;
        for (NSButton* button in buttons) {
            if (!button.hidden) united = NSUnionRect(united, [button convertRect:button.bounds toView:strip]);
        }
        if (NSIsEmptyRect(united)) return {};
        CGFloat top = strip.flipped ? NSMinY(united) : NSHeight(strip.bounds) - NSMaxY(united);

        // In full screen the bar has a window of its own, which makes room for
        // the menu bar where that covers the app (on a screen without a notch).
        const NSRect frame = native.frame;
        if (strip.window != nil && strip.window != native) {
            top += std::max(0.0, NSMaxY(frame) - NSMaxY(strip.window.frame));
        }

        // From the window's top left, in pixels.
        const CGFloat scale = native.backingScaleFactor;
        TitleBar bar;
        bar.windowButtons = {{static_cast<float>(NSMinX(united) * scale), static_cast<float>(top * scale)},
                             {static_cast<float>(NSWidth(united) * scale), static_cast<float>(NSHeight(united) * scale)}};
        // A full-screen window cannot be moved.
        if ((native.styleMask & NSWindowStyleMaskFullScreen) == 0) {
            bar.height = static_cast<float>((NSHeight(frame) - NSHeight(native.contentLayoutRect)) * scale);
        }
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
