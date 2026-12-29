#pragma once

/// @file HoverLabel.hpp
/// @brief The coordinate bubble shown next to a highlighted curve point.

#include "plot/Picking.hpp"
#include "ui/PointText.hpp"

namespace gc::ui {

/// Draws a small floating label with the @p coordinates of @p point, above
/// and to the right of it, edged in the curve's color.
void draw_hover_label(const plot::CurvePoint& point, const PointText& coordinates);

}  // namespace gc::ui
