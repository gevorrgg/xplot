#pragma once

/// @file Appearance.hpp
/// @brief Look-and-feel choices that follow the platform's conventions.

#include <SFML/Graphics/Rect.hpp>
#include <SFML/Window/WindowBase.hpp>

namespace gc::platform {

/// True where a sidebar should float over the content as a rounded island
/// (macOS since Big Sur, and especially Tahoe), false where it is docked to
/// the window edge (Windows, Linux desktops). One implementation per OS.
[[nodiscard]] bool prefers_floating_sidebar();

/// How the platform names the key that goes with letters in shortcuts:
/// "Cmd" on macOS, "Ctrl" elsewhere — for hints such as "Cmd+B".
[[nodiscard]] const char* shortcut_modifier_name();

/// True while the system is set to a dark appearance: macOS Dark Mode (also
/// when switched by Auto), "Dark" app mode on Windows, a dark color scheme
/// or GTK theme on Linux. Cheap enough to ask every frame.
[[nodiscard]] bool system_prefers_dark();

/// Draws the window's title bar dark or light, to match the app's theme,
/// where the platform lets an app choose (macOS, Windows 10 and newer).
void set_dark_title_bar(sf::WindowBase& window, bool is_dark);

/// The title bar the app draws under (extend_into_title_bar()) as it is now, in
/// pixels from the window's top left.
struct TitleBar {
    /// Height of the strip that works as a title bar: pressing on an empty
    /// part of it moves the window (drag_window()). 0 if there is none, and in
    /// full screen, where the window cannot be moved.
    float height = 0.0f;
    /// Where the close, minimise and zoom buttons are; empty if they are not
    /// over the app. In full screen they keep their place, but are only
    /// visible together with the menu bar.
    sf::FloatRect window_buttons;

    /// Equal in every field.
    bool operator==(const TitleBar&) const = default;
};

/// Lets the app draw under the title bar, so the strip takes the app's
/// colors — and changes with them, theme transitions included. On macOS the
/// title bar becomes transparent over a full-size content view, with the
/// window buttons inset as in a window with a unified toolbar (macOS Tahoe's
/// System Settings), so they can sit inside a floating sidebar — in full
/// screen too, where they appear with the menu bar (as in Keynote).
/// Elsewhere nothing changes.
void extend_into_title_bar(sf::WindowBase& window);

/// Where the title bar and the window buttons are now. Empty where the app
/// does not draw under the title bar. Lay out for it every frame, as it
/// changes when the window enters and leaves full screen.
[[nodiscard]] TitleBar measure_title_bar(const sf::WindowBase& window);

/// What a press on the title bar does, for a press on the strip the app
/// draws under: moves the window by dragging, or — on a double click — zooms
/// or minimises it, as the user set in System Settings. macOS only.
void drag_window(sf::WindowBase& window);

}  // namespace gc::platform
