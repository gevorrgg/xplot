#pragma once

/// @file Zoom.hpp
/// @brief The exponential zoom model shared by every zoom input, and how a
/// trackpad pinch is split between the X and Y axes.
///
/// Every input — wheel, pinch, keys, buttons — is turned into an *exponent*,
/// and the scale is multiplied by e^exponent. Zoom is therefore exponential:
/// equal amounts of input always change the scale by the same ratio, no
/// matter how far in or out the view already is, and zooming in by some
/// amount and out by the same amount returns exactly to the start.

#include "plot/geometry/Vec2.hpp"

#include <algorithm>
#include <cmath>

namespace gc::plot::zoom {

/// Exponent of one mouse-wheel notch (wheel delta 1.0): e^0.14 ≈ ×1.15.
inline constexpr double exponent_per_wheel_notch = 0.14;

/// Exponent of one press of + / − or one click on a zoom button: ≈ ×1.35.
inline constexpr double exponent_per_step = 0.30;

/// Gain applied to a trackpad pinch's magnification. A pinch reports how
/// much the fingers spread (0.1 = 10 %); with gain 1 the plot follows them.
inline constexpr double pinch_gain = 1.0;

/// The scale factor for a zoom exponent: e^exponent.
[[nodiscard]] inline double compute_factor(double exponent) {
    return std::exp(exponent);
}

/// Distance (in points on the trackpad, 1/72 inch: 6 points ≈ 2 mm) added to both finger
/// offsets before they are compared. It keeps the ratio sane when the
/// fingers are nearly level (or above each other): a 1-point wobble of a
/// 0-point offset would otherwise be an infinite zoom.
inline constexpr double finger_softening = 6.0;

/// Below this share of the dominant axis's change, the other axis does not
/// zoom at all; above follower_full it follows fully. Fingers never move
/// exactly along an axis, and a horizontal pinch should not creep in Y.
inline constexpr double follower_dead_zone = 0.2;
/// The share from which the other axis follows fully; see follower_dead_zone.
inline constexpr double follower_full = 0.45;

/// Largest zoom one pinch step may apply per axis (guards against glitches).
inline constexpr double max_pinch_step = 2.0;

/// Per-axis zoom factors for a pinch step in which the offset between the
/// two fingers went from @p before to @p after (trackpad points, any sign).
///
/// Each axis zooms by how much the fingers spread along it:
///
///     factorₓ = (|afterₓ| + s) / (|beforeₓ| + s),   likewise for y,
///
/// with the softening s. Spreading the fingers sideways zooms X, spreading
/// them up and down zooms Y, and an ordinary diagonal pinch zooms both. This
/// works with any grip — a thumb-and-index pinch is never horizontal, but
/// its spread can be. An axis along which the fingers moved apart much less
/// than along the other (below follower_dead_zone … follower_full of it) is
/// faded out, so the plot does not drift on the axis not being pinched.
[[nodiscard]] inline Vec2d compute_pinch_factors(Vec2d before, Vec2d after) {
    const auto log_ratio = [](double from, double to) {
        return std::log((std::abs(to) + finger_softening) / (std::abs(from) + finger_softening));
    };
    // Which axis the user pinches is judged by how far the fingers moved
    // apart along it, in points: a ratio would make a 1-point wobble of
    // nearly level fingers look like a big vertical pinch.
    const double spread_x = std::abs(std::abs(after.x) - std::abs(before.x));
    const double spread_y = std::abs(std::abs(after.y) - std::abs(before.y));
    const double dominant = std::max(spread_x, spread_y);
    if (dominant == 0.0) return {1.0, 1.0};

    const auto weight = [dominant](double spread) {
        const double ramp = std::clamp(
            (spread / dominant - follower_dead_zone) / (follower_full - follower_dead_zone), 0.0,
            1.0);
        return ramp * ramp * (3.0 - 2.0 * ramp);  // smoothstep: no jump at the thresholds
    };
    const double max_log_factor = std::log(max_pinch_step);
    const double log_factor_x = std::clamp(weight(spread_x) * log_ratio(before.x, after.x),
                                           -max_log_factor, max_log_factor);
    const double log_factor_y = std::clamp(weight(spread_y) * log_ratio(before.y, after.y),
                                           -max_log_factor, max_log_factor);
    return {std::exp(log_factor_x), std::exp(log_factor_y)};
}

}  // namespace gc::plot::zoom
