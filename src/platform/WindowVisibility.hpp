#pragma once

/// @file WindowVisibility.hpp
/// @brief Whether anything drawn into the window can be seen.

#include <SFML/Window/WindowBase.hpp>

namespace gc::platform {

/// False while drawing is wasted: the window is minimised or hidden and, on
/// macOS, also while other windows cover it completely, it is on another
/// desktop or the screen is off. Always true on Linux, where SFML gives no
/// portable way to ask. Cheap enough to ask many times a second.
[[nodiscard]] bool is_window_visible(const sf::WindowBase& window);

}  // namespace gc::platform
