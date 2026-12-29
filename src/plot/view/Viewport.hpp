#pragma once

/// @file Viewport.hpp
/// @brief Mapping between world (math) coordinates and screen pixels.

#include "plot/geometry/Mat2.hpp"
#include "plot/geometry/Vec2.hpp"

#include <SFML/Graphics/Rect.hpp>
#include <SFML/System/Vector2.hpp>

namespace gc::plot {

/// The part of the plane that is currently visible.
struct WorldBounds {
    double left;    ///< least x
    double right;   ///< greatest x
    double bottom;  ///< least y
    double top;     ///< greatest y
};

/// The camera over the coordinate plane.
///
/// It works in *world* (standard) coordinates. Which coordinates the
/// functions use is decided by the Basis; PlotTransform combines the two.
///
/// The plot is drawn inside a screen rectangle — the *canvas*. Part of it
/// may be covered by a floating panel (the macOS sidebar island, through
/// which the plot shows); the uncovered part is the *focus*. The view is
/// anchored at the focus: the viewport knows which world point is at the
/// focus centre and how many pixels one world unit takes along each axis —
/// the *scale* (sx, sy). The world Y axis points up, the screen Y axis down:
///
///     screen = focus_center + diag(sx, −sy) · (world − center)
///
/// So the origin after reset(), the zoom buttons and the axis labels stay in
/// the part the user can see, while curves still run under the panel.
///
/// The two scales are independent, so the X and Y axes can be zoomed
/// separately (a horizontal or vertical trackpad pinch); ordinary zoom
/// multiplies both by the same factor and keeps their ratio.
///
/// Zooming is animated: zoom() sets a target scale and update() moves
/// towards it smoothly, keeping the point under the cursor in place.
class Viewport {
public:
    /// Scale used at startup and by reset(), in logical points per unit.
    static constexpr double default_logical_scale = 100.0;

    /// @param pixel_scale physical pixels per logical point (2 on Retina / 4K),
    ///                   so the default view shows the same area on any screen.
    explicit Viewport(double pixel_scale = 1.0)
        : m_default_scale(default_logical_scale * pixel_scale),
          m_scale(m_default_scale, m_default_scale),
          m_target_scale(m_scale) {}

    /// The scale reset() returns to on both axes, in physical pixels per unit.
    [[nodiscard]] double default_scale() const { return m_default_scale; }

    /// Physical pixels per logical point.
    [[nodiscard]] double pixel_scale() const { return m_default_scale / default_logical_scale; }

    /// The window moved to a screen with another pixel scale: everything
    /// keeps its size in logical points. Set the new canvas afterwards.
    void set_pixel_scale(double pixel_scale);

    /// What a new canvas keeps in place.
    enum class Keep {
        ScreenPositions,  ///< every world point stays where it is on screen
        Centre,           ///< the world point in the middle stays in the middle
    };

    /// Sets the screen rectangle the plot occupies; the whole of it is in
    /// focus (nothing covers it).
    void set_canvas(const sf::FloatRect& canvas, Keep keep = Keep::ScreenPositions) {
        set_canvas(canvas, canvas, keep);
    }

    /// Sets the screen rectangle the plot occupies and the part of it that
    /// is not covered (@p focus, inside @p canvas).
    ///
    /// With Keep::ScreenPositions everything already on screen stays where it
    /// is: the world point at the new focus centre is adjusted to match, so a
    /// sidebar sliding away reveals more of the plane instead of shifting it.
    /// With Keep::Centre what was in the middle of the focus stays in the
    /// middle, as a resized window (or one going full screen) wants. (The
    /// first call simply centres the origin.)
    void set_canvas(const sf::FloatRect& canvas, const sf::FloatRect& focus,
                    Keep keep = Keep::ScreenPositions);

    /// The screen rectangle the plot is drawn in.
    [[nodiscard]] const sf::FloatRect& canvas() const { return m_canvas; }
    /// The part of canvas() that no panel covers.
    [[nodiscard]] const sf::FloatRect& focus() const { return m_focus; }

    /// True if the screen point lies inside the canvas.
    [[nodiscard]] bool contains(sf::Vector2f screen) const { return m_canvas.contains(screen); }

    /// Pixels per world unit along X and along Y.
    [[nodiscard]] Vec2d scale() const { return m_scale; }

    /// The linear part of the world → screen map, diag(sx, −sy): how a world
    /// displacement moves on screen.
    [[nodiscard]] Mat2 linear_part() const { return {m_scale.x, 0.0, 0.0, -m_scale.y}; }

    /// @name World to screen
    /// @{

    /// World (standard) coordinates → screen pixels. Screen y points down.
    [[nodiscard]] double to_screen_x(double world_x) const;
    [[nodiscard]] double to_screen_y(double world_y) const;
    [[nodiscard]] sf::Vector2f to_screen(Vec2d world) const;
    /// @}

    /// @name Screen to world
    /// @{

    /// Screen pixels → world (standard) coordinates.
    [[nodiscard]] double to_world_x(double screen_x) const;
    [[nodiscard]] double to_world_y(double screen_y) const;
    [[nodiscard]] Vec2d to_world(sf::Vector2f screen) const;
    /// @}

    /// The part of the plane the canvas shows, under panels too.
    [[nodiscard]] WorldBounds visible_bounds() const;

    /// Moves the view so that the content follows a mouse drag of
    /// @p pixel_delta.
    void pan(sf::Vector2f pixel_delta);

    /// Starts zooming around @p screen_anchor: the X scale is multiplied by
    /// @p factors.x and the Y scale by @p factors.y (> 1 zooms in, < 1 zooms
    /// out). Successive calls accumulate. Non-positive factors are ignored.
    void zoom(sf::Vector2f screen_anchor, Vec2d factors);

    /// Uniform zoom: both axes by the same @p factor.
    void zoom(sf::Vector2f screen_anchor, double factor) { zoom(screen_anchor, {factor, factor}); }

    /// Like zoom(), but applies the change at once, without animation. Used
    /// for direct manipulation such as a trackpad pinch, where the plot must
    /// follow the fingers.
    void zoom_immediately(sf::Vector2f screen_anchor, Vec2d factors);

    /// The same by one @p factor for both axes.
    void zoom_immediately(sf::Vector2f screen_anchor, double factor) {
        zoom_immediately(screen_anchor, {factor, factor});
    }

    /// Screen position of the focus centre, the anchor for keyboard and
    /// button zoom.
    [[nodiscard]] sf::Vector2f focus_center() const;

    /// Advances the zoom animation by @p elapsed_seconds.
    void update(double elapsed_seconds);

    /// True while a zoom is still moving.
    [[nodiscard]] bool is_animating() const { return m_scale != m_target_scale; }

    /// Returns to the origin at the default scale on both axes.
    void reset();

private:
    /// Changes the scale while keeping the world point under @p anchor fixed.
    void set_scale_around(Vec2d scale, sf::Vector2f anchor);

    sf::FloatRect m_canvas;
    sf::FloatRect m_focus;
    Vec2d m_center{0.0, 0.0};
    double m_default_scale;
    Vec2d m_scale;
    Vec2d m_target_scale;
    sf::Vector2f m_zoom_anchor;
};

}  // namespace gc::plot
