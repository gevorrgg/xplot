#pragma once

/// @file DisplayScale.hpp
/// @brief How many physical pixels one logical point takes on the screen,
/// and windows sized to match.

#include <SFML/System/Vector2.hpp>
#include <SFML/Window/WindowBase.hpp>

namespace gc::platform {

/// Returns the UI scale of the display @p window is on: physical pixels per
/// logical point. 1 on a classic screen; 2 on Retina and on 4K monitors used
/// at "looks like 1920×1080"; 1.5 at 150 % on Windows.
///
/// The environment variable `GC_UI_SCALE` (e.g. `GC_UI_SCALE=2`) overrides
/// the detected value — useful on Linux, where it cannot be detected.
[[nodiscard]] float displayScale(const sf::WindowBase& window);

/// The part of the display @p window is on that windows may use, without the
/// menu bar, the Dock or the taskbar, in physical pixels.
[[nodiscard]] sf::Vector2u usableScreenSize(const sf::WindowBase& window);

/// @p size, or less where it would fill more than most of a screen with
/// @p usable pixels: a window to open, its title bar and edges within reach.
[[nodiscard]] sf::Vector2u fitToScreen(sf::Vector2u size, sf::Vector2u usable);

/// Moves @p window to the middle of its display. Does nothing on Linux, where
/// the window manager places windows.
void centerWindow(sf::WindowBase& window);

/// Enlarges @p window around its middle by @p factor, after it moved to a
/// display whose scale is that much larger. Does nothing where the system
/// does it (macOS) or the scale never changes (Linux), or if the window is
/// maximised.
void rescaleWindow(sf::WindowBase& window, float factor);

/// True if sf::WindowBase::setMinimumSize() counts in logical points (macOS),
/// false if in physical pixels.
[[nodiscard]] bool minimumSizeIsInPoints();

namespace detail {
/// The platform's own value, without the override (one implementation per OS).
[[nodiscard]] float nativeDisplayScale(const sf::WindowBase& window);
}  // namespace detail

}  // namespace gc::platform
