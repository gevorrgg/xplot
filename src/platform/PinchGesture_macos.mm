// macOS implementation of PinchGestureSource. Compiled with ARC.
//
// Two kinds of events are watched:
//  - magnify events: one per step of a pinch, with the amount;
//  - every event that carries trackpad touches (gesture and touch events),
//    to know where the two fingers are. A step's finger offsets are the
//    ones current at the previous magnify event and at this one, as long
//    as the same two fingers stayed down.

#include "platform/PinchGesture.hpp"
#include "platform/NativeWindow_macos.hpp"

#include <cstdio>
#include <cstdlib>
#include <utility>

namespace gc::platform {
namespace {

/// The two fingers on the trackpad at one moment.
struct FingerPair {
    NSSet* identities = nil;  ///< NSTouch.identity of both, to recognise them later
    sf::Vector2f offset;      ///< from one to the other, in trackpad points
};

}  // namespace

struct PinchGestureSource::Impl {
    __weak NSWindow* window = nil;
    id magnifyMonitor = nil;  ///< tokens from +[NSEvent addLocalMonitorForEventsMatchingMask:]
    id touchMonitor = nil;
    std::optional<FingerPair> fingers;      ///< latest two-finger position, if two are down
    std::optional<FingerPair> atLastStep;   ///< fingers at the previous magnify event
    std::vector<Pinch> pending;
    bool debug = std::getenv("GC_DEBUG_PINCH") != nullptr;
};

namespace {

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

/// True for the event types that carry touches. Asking any other event for
/// its touches (a scroll, a key press) raises an Objective-C exception.
bool carriesTouches(NSEvent* event) {
    switch (event.type) {
        case NSEventTypeGesture:
        case NSEventTypeMagnify:
        case NSEventTypeRotate:
        case NSEventTypeSwipe:
        case NSEventTypeBeginGesture:
        case NSEventTypeEndGesture:
            return true;
        default:
            return false;
    }
}

/// The touches of @p event in @p phase; empty if it has none. Never throws:
/// an exception must not escape into SFML's event loop.
NSSet<NSTouch*>* touchesOf(NSEvent* event, NSTouchPhase phase) {
    if (!carriesTouches(event)) return [NSSet set];
    @try {
        return [event touchesMatchingPhase:phase inView:nil];
    } @catch (NSException*) {
        return [NSSet set];
    }
}

/// The two touching fingers of @p event, if exactly two are down.
///
/// Touch positions are normalised to [0, 1] on each side of the trackpad,
/// which is wider than tall, so they are scaled by its physical size
/// (points, 1/72 inch); otherwise movements along X would look smaller than
/// equal movements along Y.
std::optional<FingerPair> touchingFingers(NSEvent* event) {
    NSSet<NSTouch*>* touches = touchesOf(event, NSTouchPhaseTouching);
    if (touches.count != 2) return std::nullopt;

    NSArray<NSTouch*>* pair = touches.allObjects;
    NSSize size = pair[0].deviceSize;
    if (size.width <= 0.0 || size.height <= 0.0) size = NSMakeSize(450.0, 280.0);  // a typical trackpad

    const NSPoint a = pair[0].normalizedPosition;
    const NSPoint b = pair[1].normalizedPosition;
    return FingerPair{[NSSet setWithObjects:pair[0].identity, pair[1].identity, nil],
                      sf::Vector2f(static_cast<float>((b.x - a.x) * size.width),
                                   static_cast<float>((b.y - a.y) * size.height))};
}

/// Event types whose events may carry touches (see carriesTouches).
constexpr NSEventMask kTouchEvents =
    NSEventMaskGesture | NSEventMaskBeginGesture | NSEventMaskEndGesture | NSEventMaskRotate | NSEventMaskSwipe;

}  // namespace

PinchGestureSource::PinchGestureSource(sf::WindowBase& window) : m_impl(std::make_unique<Impl>()) {
    NSWindow* nsWindow = nativeWindow(window);
    if (nsWindow == nil) return;

    Impl* impl = m_impl.get();
    impl->window = nsWindow;

    // Events carry the individual touches only for views that accept
    // indirect (trackpad) touches; SFML's view does not by default.
    nsWindow.contentView.allowedTouchTypes |= NSTouchTypeMaskIndirect;
    nsWindow.contentView.wantsRestingTouches = NO;

    // Local monitors see every event the application dispatches, which
    // happens inside sf::Window::pollEvent(), i.e. on the main thread.
    impl->touchMonitor = [NSEvent
        addLocalMonitorForEventsMatchingMask:kTouchEvents
                                     handler:^NSEvent*(NSEvent* event) {
                                         if (event.window == impl->window) {
                                             if (auto fingers = touchingFingers(event)) {
                                                 impl->fingers = std::move(fingers);
                                             } else if (touchesOf(event, NSTouchPhaseAny).count > 0) {
                                                 impl->fingers.reset();  // not two fingers any more
                                             }
                                         }
                                         return event;
                                     }];

    impl->magnifyMonitor = [NSEvent
        addLocalMonitorForEventsMatchingMask:NSEventMaskMagnify
                                     handler:^NSEvent*(NSEvent* event) {
                                         NSWindow* target = impl->window;
                                         if (target == nil || event.window != target) return event;

                                         // The magnify event itself may carry the touches too.
                                         if (auto fingers = touchingFingers(event)) impl->fingers = std::move(fingers);
                                         if (event.phase == NSEventPhaseBegan) impl->atLastStep.reset();

                                         Pinch pinch{event.magnification, toWindowCoordinates(target, event),
                                                     std::nullopt};
                                         const auto& now = impl->fingers;
                                         const auto& before = impl->atLastStep;
                                         if (now && before && [now->identities isEqualToSet:before->identities]) {
                                             pinch.fingers = Pinch::Fingers{before->offset, now->offset};
                                         } else if (now) {
                                             // First step with these fingers: nothing to compare with
                                             // yet, so no zoom — a uniform step here would make every
                                             // one-axis pinch start with a drift on the other axis.
                                             pinch.fingers = Pinch::Fingers{now->offset, now->offset};
                                         }
                                         impl->atLastStep = now;
                                         if (event.phase == NSEventPhaseEnded ||
                                             event.phase == NSEventPhaseCancelled) {
                                             impl->atLastStep.reset();
                                         }

                                         if (impl->debug) {
                                             if (pinch.fingers) {
                                                 std::fprintf(stderr,
                                                              "pinch %+.4f  fingers (%.1f, %.1f) -> (%.1f, %.1f) pt\n",
                                                              pinch.magnification, pinch.fingers->before.x,
                                                              pinch.fingers->before.y, pinch.fingers->after.x,
                                                              pinch.fingers->after.y);
                                             } else {
                                                 std::fprintf(stderr,
                                                              "pinch %+.4f  no touches reported: uniform zoom\n",
                                                              pinch.magnification);
                                             }
                                         }
                                         impl->pending.push_back(pinch);
                                         return event;  // let SFML see it too
                                     }];
}

PinchGestureSource::~PinchGestureSource() {
    if (m_impl->magnifyMonitor != nil) [NSEvent removeMonitor:m_impl->magnifyMonitor];
    if (m_impl->touchMonitor != nil) [NSEvent removeMonitor:m_impl->touchMonitor];
}

std::vector<Pinch> PinchGestureSource::takePending() { return std::exchange(m_impl->pending, {}); }

}  // namespace gc::platform
