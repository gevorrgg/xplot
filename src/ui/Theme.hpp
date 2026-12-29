#pragma once

/// @file Theme.hpp
/// @brief The visual style of the ImGui interface.

#include <SFML/Graphics/Color.hpp>

#include <imgui.h>

namespace gc::ui {

/// Applies the application's style to the current ImGui context, with all
/// sizes (padding, rounding, borders…) multiplied by @p pixelScale, in the
/// current colors: light until setDarkTheme(). Call again, between frames,
/// when the scale changes.
void applyTheme(float pixelScale);

/// Switches the interface to the dark or the light colors: ImGui's style
/// colors and colors(). Call between frames or before anything is drawn.
void setDarkTheme(bool is_dark);

/// Converts an SFML color to ImGui's packed 32-bit format.
[[nodiscard]] ImU32 toImU32(sf::Color color, float alpha = 1.0f);

/// Converts an SFML color to ImGui's floating-point format.
[[nodiscard]] ImVec4 toImVec4(sf::Color color);

/// Converts an ImGui floating-point color to SFML.
[[nodiscard]] sf::Color toSfColor(const ImVec4& color);

/// Named colors used directly by widgets, for the current theme.
struct UiColors {
    bool is_dark;      ///< true for the dark theme
    ImVec4 text;       ///< ordinary text
    ImVec4 textMuted;  ///< secondary text
    ImVec4 textFaint;  ///< hints, barely there
    /// The floating sidebar: nearly opaque, so text stays crisp while the
    /// plot is still visible underneath, and a hairline edge.
    ImVec4 islandBackground;
    ImVec4 islandBorder;  ///< the hairline edge of the sidebar
    ImVec4 error;         ///< messages about a problem
    ImVec4 accent;        ///< check marks, sliders, the selection, the main action
    ImVec4 border;        ///< edges of cards and fields
};

/// The colors of the current theme (setDarkTheme()).
[[nodiscard]] const UiColors& colors();

/// A graph's color as drawn on the current theme's background — lighter in
/// the dark theme, as on the plot.
[[nodiscard]] sf::Color displayColor(sf::Color graphColor);

}  // namespace gc::ui
