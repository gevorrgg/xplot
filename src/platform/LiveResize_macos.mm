// macOS: AppKit tracks the mouse in a loop of its own while a window edge is
// dragged, and announces every new size from there. Compiled with ARC.

#include "platform/LiveResize.hpp"

#include "platform/NativeWindow_macos.hpp"

#include <utility>

// SFML draws through NSOpenGLView, deprecated in favour of Metal but still
// the only OpenGL path.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

namespace gc::platform {
namespace {

constexpr NSTimeInterval kFrameSeconds = 1.0 / 60.0;

}  // namespace

struct LiveResize::Impl {
    __weak NSWindow* window = nil;
    std::function<void()> redraw;
    NSMutableArray* observers = [NSMutableArray array];  ///< tokens from NSNotificationCenter
    NSTimer* timer = nil;                                ///< while an edge is dragged
    NSTimeInterval lastResize = 0.0;                     ///< system uptime when last drawn at a new size

    void resized() {
        // SFML's view leaves its OpenGL surface at the old size until the
        // mouse is released, which is what gets stretched.
        NSView* view = window.contentView;
        if ([view isKindOfClass:[NSOpenGLView class]]) [[(NSOpenGLView*)view openGLContext] update];
        redraw();
        lastResize = NSProcessInfo.processInfo.systemUptime;
    }

    void startTimer() {
        stopTimer();
        timer = [NSTimer timerWithTimeInterval:kFrameSeconds
                                       repeats:YES
                                         block:^(NSTimer*) {
                                             // Only while the edge rests: a moving one asks for frames
                                             // itself, and another in between would hold it up.
                                             const NSTimeInterval now = NSProcessInfo.processInfo.systemUptime;
                                             if (now - lastResize >= 2.0 * kFrameSeconds) redraw();
                                         }];
        [[NSRunLoop mainRunLoop] addTimer:timer forMode:NSEventTrackingRunLoopMode];
    }

    void stopTimer() {
        [timer invalidate];
        timer = nil;
    }

    void observe(NSNotificationName name, void (Impl::*handler)()) {
        [observers addObject:[[NSNotificationCenter defaultCenter] addObserverForName:name
                                                                               object:window
                                                                                queue:nil
                                                                           usingBlock:^(NSNotification*) {
                                                                               (this->*handler)();
                                                                           }]];
    }
};

LiveResize::LiveResize(sf::WindowBase& window, std::function<void()> redraw) : m_impl(std::make_unique<Impl>()) {
    NSWindow* cocoa_window = nativeWindow(window);
    if (cocoa_window == nil) return;
    m_impl->window = cocoa_window;
    m_impl->redraw = std::move(redraw);
    // A frame and the window size it was drawn for do not always reach the
    // screen together. By default the system stretches the picture to fit
    // meanwhile, and all of it shakes as the edge moves; pinned to the top left
    // corner it stays still, and at most a sliver at the edge comes late.
    cocoa_window.contentView.layerContentsPlacement = NSViewLayerContentsPlacementTopLeft;
    m_impl->observe(NSWindowDidResizeNotification, &Impl::resized);
    m_impl->observe(NSWindowWillStartLiveResizeNotification, &Impl::startTimer);
    m_impl->observe(NSWindowDidEndLiveResizeNotification, &Impl::stopTimer);
}

LiveResize::~LiveResize() {
    m_impl->stopTimer();
    for (id observer in m_impl->observers) [[NSNotificationCenter defaultCenter] removeObserver:observer];
}

}  // namespace gc::platform
