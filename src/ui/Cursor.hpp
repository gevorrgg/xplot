#pragma once

/// @file Cursor.hpp
/// @brief The mouse cursor over the interface.

namespace gc::ui {

/// Shows the pointing hand over anything clickable — buttons, the color
/// dot, the eye, presets, checkboxes, section headers — like a link.
/// Call once per frame after the whole interface has been built.
///
/// Text fields keep the I-beam ImGui gives them, and scrollbars keep the
/// arrow, as native scrollbars do.
void use_pointer_over_clickable_items();

}  // namespace gc::ui
