#pragma once

/// @file PinchGesture.hpp
/// @brief Trackpad pinch ("magnify") gestures, which SFML does not report.

#include <SFML/System/Vector2.hpp>
#include <SFML/Window/WindowBase.hpp>

#include <memory>
#include <optional>
#include <vector>

namespace gc::platform {

/// One step of a pinch gesture.
struct Pinch {
    /// How much the fingers spread since the previous step: 0.05 means 5 %
    /// further apart (zoom in), negative values mean closer (zoom out).
    double magnification;
    sf::Vector2f position;  ///< cursor position in window coordinates

    /// The offset from one finger to the other on the trackpad, at the
    /// previous step and now, in points on the trackpad's surface (1/72 in;
    /// x to the right, y up — only the sizes matter). Present when the
    /// system reports the touches and the same two fingers were down at
    /// both steps. How it changed along each axis decides how much each
    /// axis zooms; see plot::zoom::compute_pinch_factors.
    struct Fingers {
        sf::Vector2f before;  ///< at the previous step
        sf::Vector2f after;   ///< now
    };
    std::optional<Fingers> fingers;  ///< empty when the touches are not known
};

/// Collects pinch gestures made over @p window.
///
/// Implemented natively on macOS: NSEvent magnify events give the amount,
/// and the touches of the same gesture show how the fingers moved. Set the
/// environment variable GC_DEBUG_PINCH=1 to print every step to stderr. On other
/// platforms it never reports anything; there a pinch on a precision
/// touchpad usually arrives as a mouse-wheel scroll instead.
class PinchGestureSource {
public:
    /// Starts listening for pinches over @p window.
    explicit PinchGestureSource(sf::WindowBase& window);
    ~PinchGestureSource();

    PinchGestureSource(const PinchGestureSource&) = delete;
    PinchGestureSource& operator=(const PinchGestureSource&) = delete;

    /// Returns the pinch steps received since the last call. Gestures are
    /// collected while the window's events are polled, so call this right
    /// after the sf::Window::pollEvent() loop.
    [[nodiscard]] std::vector<Pinch> take_pending();

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

}  // namespace gc::platform
