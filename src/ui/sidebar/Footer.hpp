#pragma once

/// @file Footer.hpp
/// @brief The sidebar's bottom row: view buttons and the cursor position.

#include "plot/Vec2.hpp"
#include "plot/Viewport.hpp"

#include <optional>

namespace gc::ui {

/// Reset and zoom buttons, and the coordinates under the mouse if it is
/// over the plot (@p cursor, in basis coordinates).
void drawFooter(plot::Viewport& viewport, std::optional<plot::Vec2d> cursor);

}  // namespace gc::ui
