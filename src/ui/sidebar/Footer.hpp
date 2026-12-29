#pragma once

/// @file Footer.hpp
/// @brief The sidebar's bottom row: view buttons and the cursor position.

#include "plot/view/Viewport.hpp"
#include "ui/PointText.hpp"

#include <optional>

namespace gc::ui {

/// Reset and zoom buttons, and the coordinates under the mouse if it is
/// over the plot (@p cursor, in basis coordinates).
void draw_footer(plot::Viewport& viewport, const std::optional<PointText>& cursor);

}  // namespace gc::ui
