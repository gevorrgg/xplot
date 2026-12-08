#pragma once

/// @file PinchGesture.hpp
/// @brief Trackpad pinch ("magnify") gestures, which SFML does not report.

#include <SFML/System/Vector2.hpp>
#include <SFML/Window/WindowBase.hpp>

#include <memory>
#include <vector>

namespace gc {

/// One step of a pinch gesture.
struct Pinch {
    /// How much the fingers spread since the previous step: 0.05 means 5 %
    /// further apart (zoom in), negative values mean closer (zoom out).
    double magnification;
    sf::Vector2f position;  ///< cursor position in window coordinates
};

/// Collects pinch gestures made over @p window.
///
/// Implemented natively on macOS (NSEvent magnify events). On other
/// platforms it never reports anything; there a pinch on a precision
/// touchpad usually arrives as a mouse-wheel scroll instead.
class PinchGestureSource {
public:
    explicit PinchGestureSource(sf::WindowBase& window);
    ~PinchGestureSource();

    PinchGestureSource(const PinchGestureSource&) = delete;
    PinchGestureSource& operator=(const PinchGestureSource&) = delete;

    /// Returns the pinch steps received since the last call. Gestures are
    /// collected while the window's events are polled, so call this right
    /// after the sf::Window::pollEvent() loop.
    [[nodiscard]] std::vector<Pinch> takePending();

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

}  // namespace gc
