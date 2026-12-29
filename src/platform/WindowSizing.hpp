#pragma once

/// @file WindowSizing.hpp
/// @brief Windows that take the same room on every display, whatever its scale.
///
/// SFML sizes windows in points on macOS and in pixels elsewhere; this hides
/// the difference. Sizes are in logical points, scales are
/// platform::display_scale().

#include <SFML/System/Vector2.hpp>
#include <SFML/Window/WindowBase.hpp>

namespace gc::platform {

/// Gives a new window its size: @p size, or what fits the display, in the
/// middle of it. The user cannot make it smaller than @p minimum.
void open_at_size(sf::WindowBase& window, sf::Vector2u size, sf::Vector2u minimum, float scale);

/// The window moved from a display with @p old_scale to one with @p new_scale:
/// adapts its smallest size and, where the system does not do it and the
/// window is not maximised, the window itself. Call from the main loop, not
/// while the window is being moved or resized.
void adapt_to_scale(sf::WindowBase& window, sf::Vector2u minimum, float old_scale, float new_scale);

/// @p size, or less where it would fill more than most of a screen with
/// @p usable_screen pixels: the title bar and the edges stay within reach. Both in
/// physical pixels.
[[nodiscard]] sf::Vector2u fit_to_screen(sf::Vector2u size, sf::Vector2u usable_screen);

namespace detail {

// One implementation per OS; sizes in physical pixels.

/// The part of the window's display that windows may use, without the menu
/// bar, the Dock or the taskbar.
[[nodiscard]] sf::Vector2u usable_screen_size(const sf::WindowBase& window);

/// Moves the window to the middle of its display.
void center_window(sf::WindowBase& window);

/// Limits how small the user can make the window, on a display with @p scale.
void set_minimum_size(sf::WindowBase& window, sf::Vector2u pixels, float scale);

/// Makes the window @p factor times as large, around its middle.
void enlarge_window(sf::WindowBase& window, float factor);

}  // namespace detail

}  // namespace gc::platform
