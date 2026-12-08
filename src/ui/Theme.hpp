#pragma once

/// @file Theme.hpp
/// @brief The visual style of the ImGui interface.

#include <SFML/Graphics/Color.hpp>

#include <imgui.h>

namespace gc::ui {

/// Applies the application's light theme to the current ImGui context, with
/// all sizes (padding, rounding, borders…) multiplied by @p pixelScale.
void applyTheme(float pixelScale);

/// Converts an SFML color to ImGui's packed 32-bit format.
[[nodiscard]] ImU32 toImU32(sf::Color color, float alpha = 1.0f);

/// Converts an SFML color to ImGui's floating-point format.
[[nodiscard]] ImVec4 toImVec4(sf::Color color);

/// Converts an ImGui floating-point color to SFML.
[[nodiscard]] sf::Color toSfColor(const ImVec4& color);

/// Named colors used directly by widgets.
namespace palette {
inline constexpr ImVec4 kText{0.13f, 0.14f, 0.18f, 1.0f};
inline constexpr ImVec4 kTextMuted{0.50f, 0.52f, 0.59f, 1.0f};
inline constexpr ImVec4 kTextFaint{0.70f, 0.71f, 0.76f, 1.0f};
/// The floating sidebar: nearly opaque white, so text stays crisp while the
/// plot is still visible underneath, and a hairline edge.
inline constexpr ImVec4 kIslandBackground{1.0f, 1.0f, 1.0f, 0.88f};
inline constexpr ImVec4 kIslandBorder{0.0f, 0.0f, 0.0f, 0.10f};
inline constexpr ImVec4 kError{0.80f, 0.20f, 0.20f, 1.0f};
inline constexpr ImVec4 kAccent{0.31f, 0.27f, 0.90f, 1.0f};
inline constexpr ImVec4 kBorder{0.89f, 0.90f, 0.93f, 1.0f};
}  // namespace palette

}  // namespace gc::ui
