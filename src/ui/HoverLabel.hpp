#pragma once

/// @file HoverLabel.hpp
/// @brief The coordinate bubble shown next to a highlighted curve point.

#include "plot/Picking.hpp"
#include "ui/Fonts.hpp"

namespace gc::ui {

/// Draws a small floating label with the coordinates of @p point.
/// @p pixelScale is physical pixels per logical point.
void drawHoverLabel(const plot::CurvePoint& point, const Fonts& fonts, float pixelScale);

}  // namespace gc::ui
