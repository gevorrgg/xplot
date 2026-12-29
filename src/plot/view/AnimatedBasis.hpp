#pragma once

/// @file AnimatedBasis.hpp
/// @brief The current basis, with smooth transitions between bases.

#include "plot/view/Basis.hpp"

namespace gc::plot {

/// Holds the basis the plot is drawn in and animates changes to it.
///
/// Three ways to change it:
///  - jump_to() applies at once (typing the components);
///  - follow() glides after a moving target (dragging a vector): every frame
///    the basis covers the same fraction of the remaining distance, an
///    exponential approach with time constant kFollowSeconds. It smooths
///    the jumps between mouse events and snapping without noticeable lag;
///  - animateTo() is a timed transition for jumps such as presets: the plane
///    turns and stretches into the new basis along the path of
///    Basis::interpolate() — to a mirror image it turns over like a page;
///  - rotateBy() turns the plane by a given angle. Unlike animateTo(), which
///    takes the short way round, it turns through exactly that angle: 270°
///    is three quarters of a turn, not −90°.
class AnimatedBasis {
public:
    /// Length of an animated transition.
    static constexpr double kDurationSeconds = 0.45;

    /// Time constant of follow(): after this long 63 % of the remaining
    /// distance is covered, after three times as long 95 %.
    static constexpr double kFollowSeconds = 0.03;

    /// The basis to draw this frame.
    [[nodiscard]] const Basis& current() const { return m_current; }

    /// Where the basis is heading; equals current() when not animating.
    [[nodiscard]] const Basis& target() const { return m_target; }

    /// True while the basis is on its way to target().
    [[nodiscard]] bool isAnimating() const { return m_current != m_target; }

    /// Switches to @p basis immediately, cancelling any animation.
    void jump_to(const Basis& basis);

    /// Starts a smooth transition from the current basis to @p basis.
    void animateTo(const Basis& basis);

    /// Turns the basis by @p radians (counter-clockwise if positive),
    /// animated through the whole angle. An animation in progress is
    /// finished first, so the turn starts from where it was heading.
    void rotateBy(double radians);

    /// Makes the basis glide towards @p basis (see the class comment).
    /// Called again with a new target, it continues from where it is.
    void follow(const Basis& basis);

    /// Advances the animation by @p elapsed_seconds.
    void update(double elapsed_seconds);

private:
    Basis m_start;
    Basis m_current;
    Basis m_target;
    /// How update() moves the current basis towards the target.
    enum class Motion {
        Interpolate,  ///< animateTo(): Basis::interpolate(start, target, eased progress)
        Rotate,       ///< rotateBy(): start turned by the eased fraction of m_angle
        Follow,       ///< follow(): exponential approach
    };

    Motion m_motion = Motion::Interpolate;
    double m_progress = 1.0;  ///< 0 → 1 over a timed transition
    double m_duration = kDurationSeconds;  ///< of the current timed transition
    double m_angle = 0.0;     ///< total turn of a rotation, radians
};

}  // namespace gc::plot
