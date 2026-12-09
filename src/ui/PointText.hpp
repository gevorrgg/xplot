#pragma once

/// @file PointText.hpp
/// @brief The coordinates of a point as text, as precise as the zoom.

#include "math/NumberFormat.hpp"
#include "plot/Vec2.hpp"

#include <string>

namespace gc::ui {

struct PointText {
    std::string x;
    std::string y;
};

/// Writes @p coordinates with enough digits to tell neighbouring pixels apart.
/// @param unitsPerPixel plot::PlotTransform::unitsPerPixel().
[[nodiscard]] inline PointText describePoint(plot::Vec2d coordinates, plot::Vec2d unitsPerPixel) {
    const auto text = [](double value, double resolution) {
        return math::formatNumber(value, math::significantDigitsFor(value, resolution));
    };
    return {text(coordinates.x, unitsPerPixel.x), text(coordinates.y, unitsPerPixel.y)};
}

}  // namespace gc::ui
