#pragma once

/// @file ThemeTransition.hpp
/// @brief The new theme spreading over the window as a growing circle.

#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/RenderWindow.hpp>
#include <SFML/Graphics/Shader.hpp>
#include <SFML/Graphics/Texture.hpp>

#include <optional>

namespace gc {

/// A radial reveal of the new theme.
///
/// When the theme is about to change, capture() takes a picture of the
/// window in the old theme. Once the window is drawn in the new one, start()
/// begins the reveal: draw() lays the old picture over every frame except
/// inside a circle that grows from the theme button until it covers the
/// window — or, inward, keeps the old picture only inside a circle that
/// shrinks into the button. The circle's edge is softened over a pixel or two by a fragment
/// shader, and it casts a soft shadow on the layer below. Without shader support capture() fails and the theme simply
/// switches.
class ThemeTransition {
public:
    /// Duration of the reveal, in seconds; it eases in and out.
    static constexpr double duration_seconds = 0.7;

    /// Which of the two pictures is inside the circle.
    enum class Direction {
        Outward,  ///< the new theme grows from the button (to dark)
        Inward,   ///< the old theme shrinks into the button (to light)
    };

    /// Takes a picture of @p window as drawn so far: call after drawing a
    /// frame and before displaying it. False if it cannot be animated.
    [[nodiscard]] bool capture(const sf::RenderWindow& window);

    /// True after capture() and until start().
    [[nodiscard]] bool is_ready() const { return m_is_ready; }

    /// Starts revealing around @p center (pixels, from the top left) in a
    /// window of @p size pixels. The circle casts a shadow @p shadow_width
    /// pixels wide on what is around it.
    void start(sf::Vector2f center, sf::Vector2f size, Direction direction = Direction::Outward,
               float shadow_width = 28.0f);

    /// Stops at once — the window was resized and the picture no longer fits.
    void cancel() {
        m_is_ready = false;
        m_progress.reset();
    }

    /// True while the reveal is on screen.
    [[nodiscard]] bool is_running() const { return m_progress.has_value(); }

    /// Advances by @p elapsed_seconds and draws the old picture around the circle;
    /// nothing when no reveal is running.
    void draw(sf::RenderTarget& target, double elapsed_seconds);

    /// The circle's radius at @p progress (0 … 1, linear in time) when the
    /// farthest corner is @p final_radius away: eased in and out, from 0 to it.
    [[nodiscard]] static float compute_radius(double progress, float final_radius);

private:
    /// Loads the shader on first use; false if shaders are not available.
    [[nodiscard]] bool ensure_shader();

    std::optional<sf::Shader> m_shader;
    bool m_has_shader_failed = false;
    std::optional<sf::Texture> m_snapshot;  ///< made on the first capture: a texture needs a GL context
    bool m_is_ready = false;
    std::optional<double> m_progress;  ///< 0 … 1 while revealing
    Direction m_direction = Direction::Outward;
    float m_shadow_width = 28.0f;
    sf::Vector2f m_center;
    float m_final_radius = 0.0f;
    float m_window_height = 0.0f;
};

}  // namespace gc
