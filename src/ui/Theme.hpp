#pragma once

/// @file Theme.hpp
/// @brief The visual style of the ImGui interface.

#include <SFML/Graphics/Color.hpp>

#include <imgui.h>

namespace gc::ui {

/// Applies the application's style to the current ImGui context, with all
/// sizes (padding, rounding, borders…) multiplied by @p pixel_scale, in the
/// current colors: light until set_dark_theme(). Call again, between frames,
/// when the scale changes.
void apply_theme(float pixel_scale);

/// Switches the interface to the dark or the light colors: ImGui's style
/// colors and colors(). Call between frames or before anything is drawn.
void set_dark_theme(bool is_dark);

/// Converts an SFML color to ImGui's packed 32-bit format.
[[nodiscard]] ImU32 to_im_u32(sf::Color color, float alpha = 1.0f);

/// Converts an SFML color to ImGui's floating-point format.
[[nodiscard]] ImVec4 to_im_vec4(sf::Color color);

/// Converts an ImGui floating-point color to SFML.
[[nodiscard]] sf::Color to_sf_color(const ImVec4& color);

/// Named colors used directly by widgets, for the current theme.
struct UiColors {
    bool is_dark;      ///< true for the dark theme
    ImVec4 text;       ///< ordinary text
    ImVec4 text_muted;  ///< secondary text
    ImVec4 text_faint;  ///< hints, barely there
    /// The floating sidebar: nearly opaque, so text stays crisp while the
    /// plot is still visible underneath, and a hairline edge.
    ImVec4 island_background;
    ImVec4 island_border;  ///< the hairline edge of the sidebar
    ImVec4 error;         ///< messages about a problem
    ImVec4 accent;        ///< check marks, sliders, the selection, the main action
    ImVec4 border;        ///< edges of cards and fields
};

/// The colors of the current theme (set_dark_theme()).
[[nodiscard]] const UiColors& colors();

/// A graph's color as drawn on the current theme's background — lighter in
/// the dark theme, as on the plot.
[[nodiscard]] sf::Color display_color(sf::Color graph_color);

}  // namespace gc::ui
