// macOS: sidebars are inset, rounded panels the content shows through.

#include "platform/Appearance.hpp"

#include "platform/NativeWindow_macos.hpp"

#include <algorithm>

namespace gc::platform {
namespace {

void clear_title_bar_background(NSWindow* window);
void update_open_gl_surface();
NSArray<NSButton*>* window_buttons(NSWindow* window);

}  // namespace

bool prefers_floating_sidebar() {
    return true;
}

const char* shortcut_modifier_name() {
    return "Cmd";
}

bool system_prefers_dark() {
    @autoreleasepool {
        // The application's appearance follows the system's unless set (only
        // the window's is): it changes as soon as the user switches, also
        // when Auto switches at sunset.
        if (NSApp == nil) return false;
        NSAppearanceName appearance = [[NSApp effectiveAppearance]
            bestMatchFromAppearancesWithNames:@[ NSAppearanceNameAqua, NSAppearanceNameDarkAqua ]];
        return [appearance isEqualToString:NSAppearanceNameDarkAqua];
    }
}

void set_dark_title_bar(sf::WindowBase& window, bool is_dark) {
    @autoreleasepool {
        NSWindow* cocoa_window = platform::native_window(window);
        if (cocoa_window == nil) return;
        cocoa_window.appearance = [NSAppearance
            appearanceNamed:is_dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
    }
}

void extend_into_title_bar(sf::WindowBase& window) {
    @autoreleasepool {
        NSWindow* cocoa_window = platform::native_window(window);
        if (cocoa_window == nil) return;
        cocoa_window.styleMask |= NSWindowStyleMaskFullSizeContentView;
        cocoa_window.titlebarAppearsTransparent = YES;
        cocoa_window.titleVisibility = NSWindowTitleHidden;  // the sidebar's header names the app
        // An empty toolbar in the unified style moves the window buttons in
        // from the corner, evenly (19 points each way), as in System Settings.
        cocoa_window.toolbar = [[NSToolbar alloc] initWithIdentifier:@"XPlotTitleBar"];
        cocoa_window.toolbarStyle = NSWindowToolbarStyleUnified;

        [cocoa_window layoutIfNeeded];
        clear_title_bar_background(cocoa_window);
        update_open_gl_surface();  // the content view grew by the title bar's height
    }
}

TitleBar measure_title_bar(const sf::WindowBase& window) {
    @autoreleasepool {
        NSWindow* cocoa_window = platform::native_window(window);
        if (cocoa_window == nil ||
            (cocoa_window.styleMask & NSWindowStyleMaskFullSizeContentView) == 0)
            return {};

        // The three buttons' union in the title bar. The bar is at the top of
        // its window, but as the window enters full screen it is for a moment
        // elsewhere: measured from the bar, the buttons stay in their place.
        NSArray<NSButton*>* buttons = window_buttons(cocoa_window);
        NSView* title_bar_view = buttons.firstObject.superview;
        NSRect buttons_area = NSZeroRect;
        for (NSButton* button in buttons) {
            if (!button.hidden)
                buttons_area = NSUnionRect(buttons_area, [button convertRect:button.bounds
                                                                      toView:title_bar_view]);
        }
        if (NSIsEmptyRect(buttons_area)) return {};
        CGFloat top = title_bar_view.flipped
                          ? NSMinY(buttons_area)
                          : NSHeight(title_bar_view.bounds) - NSMaxY(buttons_area);

        // In full screen the bar has a window of its own, which makes room for
        // the menu bar where that covers the app (on a screen without a notch).
        const NSRect frame = cocoa_window.frame;
        if (title_bar_view.window != nil && title_bar_view.window != cocoa_window) {
            top += std::max(0.0, NSMaxY(frame) - NSMaxY(title_bar_view.window.frame));
        }

        // From the window's top left, in pixels.
        const CGFloat scale = cocoa_window.backingScaleFactor;
        TitleBar measured_title_bar;
        measured_title_bar.window_buttons = {
            {static_cast<float>(NSMinX(buttons_area) * scale), static_cast<float>(top * scale)},
            {static_cast<float>(NSWidth(buttons_area) * scale),
             static_cast<float>(NSHeight(buttons_area) * scale)}};
        // A full-screen window cannot be moved.
        if ((cocoa_window.styleMask & NSWindowStyleMaskFullScreen) == 0) {
            measured_title_bar.height = static_cast<float>(
                (NSHeight(frame) - NSHeight(cocoa_window.contentLayoutRect)) * scale);
        }
        return measured_title_bar;
    }
}

void drag_window(sf::WindowBase& window) {
    @autoreleasepool {
        NSWindow* cocoa_window = platform::native_window(window);
        if (cocoa_window == nil) return;
        NSEvent* event = [NSApp currentEvent];
        const bool is_pressed =
            event != nil && event.type == NSEventTypeLeftMouseDown && event.window == cocoa_window;

        if (is_pressed && event.clickCount == 2) {
            // As a double click on a title bar: Desktop & Dock → "Double-click
            // a window's title bar to" zoom (the default), minimise, or nothing.
            NSString* action = [[NSUserDefaults standardUserDefaults] stringForKey:@"AppleActionOnDoubleClick"];
            if ([action isEqualToString:@"Minimize"]) {
                [cocoa_window performMiniaturize:nil];
            } else if (![action isEqualToString:@"None"]) {
                [cocoa_window performZoom:nil];
            }
            return;
        }

        // The press SFML reported may no longer be the current event; a
        // fresh one at the mouse serves the drag as well.
        if (!is_pressed) {
            event = [NSEvent mouseEventWithType:NSEventTypeLeftMouseDown
                                       location:[cocoa_window mouseLocationOutsideOfEventStream]
                                  modifierFlags:0
                                      timestamp:[[NSProcessInfo processInfo] systemUptime]
                                   windowNumber:cocoa_window.windowNumber
                                        context:nil
                                    eventNumber:0
                                     clickCount:1
                                       pressure:1.0f];
        }
        [cocoa_window performWindowDragWithEvent:event];
    }
}

namespace {

/// Leaves nothing of the title bar but the window buttons. A transparent title
/// bar gets its background back in full screen, where it would be an opaque
/// strip over the top of the app. The system does that by unhiding the view,
/// the same one all along, so it is made clear once rather than hidden.
void clear_title_bar_background(NSWindow* window) {
    NSArray<NSButton*>* buttons = window_buttons(window);
    for (NSView* view in buttons.firstObject.superview.subviews) {
        if (![buttons containsObject:(NSButton*)view]) view.alphaValue = 0.0;
    }
}

/// Makes the OpenGL surface follow its view after the view changed size
/// without a resize (SFML draws through NSOpenGLContext, deprecated in
/// favour of Metal but still the only OpenGL path).
void update_open_gl_surface() {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    [[NSOpenGLContext currentContext] update];
#pragma clang diagnostic pop
}

/// The window's close, minimise and zoom buttons.
NSArray<NSButton*>* window_buttons(NSWindow* window) {
    NSMutableArray<NSButton*>* buttons = [NSMutableArray array];
    for (const NSWindowButton kind :
         {NSWindowCloseButton, NSWindowMiniaturizeButton, NSWindowZoomButton}) {
        NSButton* button = [window standardWindowButton:kind];
        if (button != nil) [buttons addObject:button];
    }
    return buttons;
}

}  // namespace
}  // namespace gc::platform
