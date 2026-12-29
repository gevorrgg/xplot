#pragma once

/// @file WindowSizing.hpp
/// @brief Windows that take the same room on every display, whatever its scale.
///
/// SFML sizes windows in points on macOS and in pixels elsewhere; this hides
/// the difference. Sizes are in logical points, scales are
/// platform::displayScale().

#include <SFML/System/Vector2.hpp>
#include <SFML/Window/WindowBase.hpp>

namespace gc::platform {

/// Gives a new window its size: @p size, or what fits the display, in the
/// middle of it. The user cannot make it smaller than @p minimum.
void openAtSize(sf::WindowBase& window, sf::Vector2u size, sf::Vector2u minimum, float scale);

/// The window moved from a display with @p oldScale to one with @p newScale:
/// adapts its smallest size and, where the system does not do it and the
/// window is not maximised, the window itself. Call from the main loop, not
/// while the window is being moved or resized.
void adaptToScale(sf::WindowBase& window, sf::Vector2u minimum, float oldScale, float newScale);

/// @p size, or less where it would fill more than most of a screen with
/// @p usable_screen pixels: the title bar and the edges stay within reach. Both in
/// physical pixels.
[[nodiscard]] sf::Vector2u fitToScreen(sf::Vector2u size, sf::Vector2u usable_screen);

namespace detail {

// One implementation per OS; sizes in physical pixels.

/// The part of the window's display that windows may use, without the menu
/// bar, the Dock or the taskbar.
[[nodiscard]] sf::Vector2u usableScreenSize(const sf::WindowBase& window);

/// Moves the window to the middle of its display.
void centerWindow(sf::WindowBase& window);

/// Limits how small the user can make the window, on a display with @p scale.
void setMinimumSize(sf::WindowBase& window, sf::Vector2u pixels, float scale);

/// Makes the window @p factor times as large, around its middle.
void enlargeWindow(sf::WindowBase& window, float factor);

}  // namespace detail

}  // namespace gc::platform
