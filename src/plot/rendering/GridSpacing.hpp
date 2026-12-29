#pragma once

/// @file GridSpacing.hpp
/// @brief Choosing "nice" grid steps and formatting axis labels.

#include <string>

namespace gc::plot {

/// Distance between grid lines in world units.
struct GridSpacing {
    double major;  ///< labelled lines
    double minor;  ///< faint subdivisions between major lines
};

/// Picks the smallest major step of the form 1, 2 or 5 × 10ⁿ whose lines
/// are at least @p min_major_pixels apart at the given scale. Major steps of
/// 1 and 5 are split in 5 minor steps, a step of 2 in 4.
[[nodiscard]] GridSpacing choose_grid_spacing(double pixels_per_unit,
                                              double min_major_pixels = 90.0);

/// Formats an axis label for @p coordinate on a grid with step @p step:
/// just enough digits to tell neighbouring labels apart, a real minus sign,
/// and scientific notation for very large steps (`2·10⁶`) and, on very fine
/// grids, for values near zero (`2·10⁻⁵`, but `1.00002`).
[[nodiscard]] std::string format_tick_label(double coordinate, double step);

}  // namespace gc::plot
