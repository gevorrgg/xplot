// macOS implementation of PinchGestureSource. Compiled with ARC.

#include "app/PinchGesture.hpp"

#import <AppKit/AppKit.h>

namespace gc {

struct PinchGestureSource::Impl {
    __weak NSWindow* window = nil;
    id monitor = nil;  ///< token returned by +[NSEvent addLocalMonitorForEventsMatchingMask:]
    std::vector<Pinch> pending;
};

namespace {

/// SFML's native handle on macOS is an NSWindow* (or an NSView* for windows
/// created from an existing view).
NSWindow* windowFromHandle(sf::WindowHandle handle) {
    id object = (__bridge id)handle;
    if ([object isKindOfClass:[NSWindow class]]) return object;
    if ([object isKindOfClass:[NSView class]]) return [(NSView*)object window];
    return nil;
}

/// Converts an event location to SFML window coordinates: backing pixels
/// (SFML renders at native resolution), origin at the top-left corner of the
/// content area, Y pointing down.
sf::Vector2f toWindowCoordinates(NSWindow* window, NSEvent* event) {
    NSView* view = window.contentView;
    const NSPoint point = [view convertPoint:event.locationInWindow fromView:nil];
    const CGFloat y = view.isFlipped ? point.y : view.bounds.size.height - point.y;
    const CGFloat scale = window.backingScaleFactor;
    return {static_cast<float>(point.x * scale), static_cast<float>(y * scale)};
}

}  // namespace

PinchGestureSource::PinchGestureSource(sf::WindowBase& window) : m_impl(std::make_unique<Impl>()) {
    NSWindow* nsWindow = windowFromHandle(window.getNativeHandle());
    if (nsWindow == nil) return;

    Impl* impl = m_impl.get();
    impl->window = nsWindow;

    // A local monitor sees every event the application dispatches, which
    // happens inside sf::Window::pollEvent(), i.e. on the main thread.
    impl->monitor = [NSEvent
        addLocalMonitorForEventsMatchingMask:NSEventMaskMagnify
                                     handler:^NSEvent*(NSEvent* event) {
                                         NSWindow* target = impl->window;
                                         if (target != nil && event.window == target) {
                                             impl->pending.push_back(
                                                 {event.magnification,
                                                  toWindowCoordinates(target, event)});
                                         }
                                         return event;  // let SFML see it too
                                     }];
}

PinchGestureSource::~PinchGestureSource() {
    if (m_impl->monitor != nil) [NSEvent removeMonitor:m_impl->monitor];
}

std::vector<Pinch> PinchGestureSource::takePending() { return std::exchange(m_impl->pending, {}); }

}  // namespace gc
