#pragma once

/// @file ThemeSwitch.hpp
/// @brief The light or dark theme, following the system, and the button in
/// the top right corner that switches it.

#include <SFML/Graphics/Rect.hpp>
#include <SFML/System/Vector2.hpp>

#include <optional>

namespace gc::ui {

/// Which theme is in use, and the moon / sun button that switches it.
///
/// The theme follows the system's appearance: dark while the system is dark.
/// The button overrides that — a moon in the light theme, a sun in the dark
/// one — until the system's appearance next changes, which it then follows
/// again.
///
/// The button is shown when the app starts, fades away after a few seconds,
/// and comes back while the mouse is near the top right corner.
class ThemeSwitch {
public:
    /// How long the button stays after the start, in seconds.
    static constexpr double intro_seconds = 3.0;
    /// How long it stays after the mouse leaves the corner, in seconds.
    static constexpr double linger_seconds = 1.0;
    /// Time to fade in or out, in seconds.
    static constexpr double fade_seconds = 0.3;
    /// The corner that brings the button back, in logical points from the
    /// window's top right.
    static constexpr float logical_corner_size = 140.0f;
    /// Side of the button, in logical points.
    static constexpr float logical_button_size = 32.0f;

    /// @param margin gap between the button and the window edges, in logical points.
    explicit ThemeSwitch(float margin) : m_margin(margin) {}

    /// Follows the system's appearance, @p system_dark, asked for every frame;
    /// when it changes, the theme becomes the system's again.
    void follow_system(bool system_dark);

    /// True if the dark theme is chosen, by the user or the system.
    [[nodiscard]] bool is_dark() const { return m_is_dark; }

    /// The middle of the window buttons' row, in pixels from the top, when
    /// they are drawn over the app: the button lines up with them.
    void set_row(std::optional<float> center_y) { m_row_center = center_y; }

    /// Switches between the light and the dark theme.
    void toggle() { m_is_dark = !m_is_dark; }

    /// Advances the fading by @p elapsed_seconds and draws the button while it is
    /// visible; a click on it switches the theme. @p window_size in pixels.
    void draw(double elapsed_seconds, sf::Vector2f window_size);

    /// True if @p point is on the button while it can be seen: input there
    /// is not for the plot.
    [[nodiscard]] bool covers(sf::Vector2f point, sf::Vector2f window_size) const;

    /// The middle of the button in a window of @p window_size, in pixels: where
    /// a change of theme spreads from.
    [[nodiscard]] sf::Vector2f center(sf::Vector2f window_size) const {
        return bounds(window_size).getCenter();
    }

    /// True while the button is fading or about to fade.
    [[nodiscard]] bool is_animating() const {
        return m_seconds_left > 0.0 ? !m_is_mouse_near || m_fade_progress < 1.0
                                    : m_fade_progress > 0.0;
    }

    /// How visible the button is, eased: 0 hidden … 1 fully shown.
    [[nodiscard]] float opacity() const;

private:
    /// Where the button is, in pixels.
    [[nodiscard]] sf::FloatRect bounds(sf::Vector2f window_size) const;
    /// True if the mouse is near the window's top right corner.
    [[nodiscard]] bool is_mouse_in_corner(sf::Vector2f window_size) const;

    float m_margin;
    std::optional<float> m_row_center;     ///< the window buttons' row, in pixels
    std::optional<bool> m_is_system_dark;  ///< the system's appearance when last asked
    bool m_is_dark = false;
    double m_seconds_left = intro_seconds;  ///< seconds left before the button fades
    bool m_is_mouse_near = false;           ///< the mouse was in the corner in the last frame
    double m_fade_progress = 1.0;           ///< 0 hidden … 1 shown, linear in time
};

}  // namespace gc::ui
