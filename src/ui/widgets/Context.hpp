#pragma once

/// @file Context.hpp
/// @brief What every widget needs to know: the fonts and the display scale.

#include "ui/Fonts.hpp"

#include <imgui.h>

namespace gc::ui {

/// The fonts and the scale the widgets draw with. Like ImGui's own context
/// it is global: there is one interface per process.
struct Context {
    Fonts fonts;              ///< the loaded fonts
    float pixel_scale = 1.0f;  ///< physical pixels per logical point (2 on Retina / 4K)
};

/// Installs the context. Call once, after the fonts are loaded and before
/// the first frame is drawn.
void set_context(const Context& context);

/// What set_context() was last given.
[[nodiscard]] const Context& context();

/// The fonts of the current context().
[[nodiscard]] inline const Fonts& fonts() { return context().fonts; }

/// Converts a length in logical points to physical pixels.
[[nodiscard]] inline float to_pixels(float points) {
    return points * context().pixel_scale;
}

/// Converts a size in logical points to physical pixels.
[[nodiscard]] inline ImVec2 to_pixels(float x, float y) {
    return {to_pixels(x), to_pixels(y)};
}

}  // namespace gc::ui
