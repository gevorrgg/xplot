#pragma once

/// @file PointText.hpp
/// @brief The coordinates of a point as text, as precise as the zoom.

#include "math/NumberFormat.hpp"
#include "plot/geometry/Vec2.hpp"

#include <string>

namespace gc::ui {

/// The two coordinates of a point, ready to show.
struct PointText {
    std::string x;  ///< the first coordinate
    std::string y;  ///< the second coordinate
};

/// Writes @p coordinates with enough digits to tell neighbouring pixels apart.
/// @param coordinates the point, in the current basis.
/// @param unitsPerPixel plot::PlotTransform::unitsPerPixel().
[[nodiscard]] inline PointText describePoint(plot::Vec2d coordinates, plot::Vec2d unitsPerPixel) {
    const auto text = [](double value, double resolution) {
        return math::formatNumber(value, math::choose_significant_digits(value, resolution));
    };
    return {text(coordinates.x, unitsPerPixel.x), text(coordinates.y, unitsPerPixel.y)};
}

}  // namespace gc::ui
