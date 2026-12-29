#pragma once

/// @file DisplayScale.hpp
/// @brief How many physical pixels one logical point takes on the screen.

#include <SFML/Window/WindowBase.hpp>

namespace gc::platform {

/// Returns the UI scale of the display @p window is on: physical pixels per
/// logical point. 1 on a classic screen; 2 on Retina and on 4K monitors used
/// at "looks like 1920×1080"; 1.5 at 150 % on Windows.
///
/// The environment variable `GC_UI_SCALE` (e.g. `GC_UI_SCALE=2`) overrides
/// the detected value — useful on Linux, where it cannot be detected.
[[nodiscard]] float display_scale(const sf::WindowBase& window);

namespace detail {
/// The platform's own value, without the override (one implementation per OS).
[[nodiscard]] float native_display_scale(const sf::WindowBase& window);
}  // namespace detail

}  // namespace gc::platform
