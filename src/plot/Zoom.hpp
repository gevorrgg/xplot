#pragma once

/// @file Zoom.hpp
/// @brief The exponential zoom model shared by every zoom input.
///
/// Every input — wheel, pinch, keys, buttons — is turned into an *exponent*,
/// and the scale is multiplied by e^exponent. Zoom is therefore exponential:
/// equal amounts of input always change the scale by the same ratio, no
/// matter how far in or out the view already is, and zooming in by some
/// amount and out by the same amount returns exactly to the start.

#include <cmath>

namespace gc::plot::zoom {

/// Exponent of one mouse-wheel notch (wheel delta 1.0): e^0.14 ≈ ×1.15.
inline constexpr double kPerWheelNotch = 0.14;

/// Exponent of one press of + / − or one click on a zoom button: ≈ ×1.35.
inline constexpr double kPerStep = 0.30;

/// Gain applied to a trackpad pinch's magnification. A pinch reports how
/// much the fingers spread (0.1 = 10 %); with gain 1 the plot follows them.
inline constexpr double kPinchGain = 1.0;

/// The scale factor for a zoom exponent: e^exponent.
[[nodiscard]] inline double factor(double exponent) { return std::exp(exponent); }

}  // namespace gc::plot::zoom
