// macOS: sidebars are inset, rounded panels the content shows through.

#include "platform/Appearance.hpp"

#include "platform/NativeWindow_macos.hpp"

#include <objc/runtime.h>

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

/// In full screen the toolbar would be an opaque strip over the top of the
/// app: lets it hide and slide in with the menu bar instead. (Taking it away
/// for that time makes the window buttons jump when the window comes back.)
/// Only the window's delegate can ask for this, and it is SFML's, which leaves
/// the method out: adds it there.
void hideToolbarInFullScreen(NSWindow* window) {
    id<NSWindowDelegate> delegate = window.delegate;
    if (delegate == nil) return;
    const SEL selector = @selector(window:willUseFullScreenPresentationOptions:);
    const IMP options = imp_implementationWithBlock(
        ^NSApplicationPresentationOptions(id, NSWindow*, NSApplicationPresentationOptions proposed) {
            return proposed | NSApplicationPresentationAutoHideToolbar;
        });
    const char* types = protocol_getMethodDescription(@protocol(NSWindowDelegate), selector, NO, YES).types;
    class_addMethod(object_getClass(delegate), selector, options, types);
    // The window looks up what its delegate answers only when it is set.
    window.delegate = nil;
    window.delegate = delegate;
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

void setDarkTitleBar(sf::WindowBase& window, bool dark) {
    @autoreleasepool {
        NSWindow* native = nativeWindow(window);
        if (native == nil) return;
        native.appearance = [NSAppearance appearanceNamed:dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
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
        hideToolbarInFullScreen(native);
        native.toolbar = [[NSToolbar alloc] initWithIdentifier:@"XPlotTitleBar"];
        native.toolbarStyle = NSWindowToolbarStyleUnified;

        [native layoutIfNeeded];
        updateOpenGLSurface();  // the content view grew by the title bar's height
    }
}

TitleBar titleBar(const sf::WindowBase& window) {
    @autoreleasepool {
        NSWindow* native = nativeWindow(window);
        // In full screen the window buttons are not over the app: they slide
        // in with the menu bar, in a bar of their own.
        if (native == nil || (native.styleMask & NSWindowStyleMaskFullSizeContentView) == 0 ||
            (native.styleMask & NSWindowStyleMaskFullScreen) != 0) {
            return {};
        }
        const CGFloat scale = native.backingScaleFactor;
        const CGFloat windowHeight = NSHeight(native.frame);
        TitleBar bar;
        bar.height = static_cast<float>((windowHeight - NSHeight(native.contentLayoutRect)) * scale);

        // The three buttons' union, from the top left, in pixels.
        NSRect buttons = NSZeroRect;
        for (const NSWindowButton kind : {NSWindowCloseButton, NSWindowMiniaturizeButton, NSWindowZoomButton}) {
            NSButton* button = [native standardWindowButton:kind];
            if (button != nil && !button.hidden) {
                buttons = NSUnionRect(buttons, [button convertRect:button.bounds toView:nil]);
            }
        }
        if (NSIsEmptyRect(buttons)) return {};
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
