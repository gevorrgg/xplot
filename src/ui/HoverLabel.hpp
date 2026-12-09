#pragma once

/// @file HoverLabel.hpp
/// @brief The coordinate bubble shown next to a highlighted curve point.

#include "plot/Picking.hpp"

namespace gc::ui {

/// Draws a small floating label with the coordinates of @p point, above and
/// to the right of it, edged in the curve's color.
void drawHoverLabel(const plot::CurvePoint& point);

}  // namespace gc::ui
