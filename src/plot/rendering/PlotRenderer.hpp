#pragma once

/// @file PlotRenderer.hpp
/// @brief Draws the coordinate plane and all curves with SFML.

#include "plot/Palette.hpp"
#include "plot/Picking.hpp"
#include "plot/Scene.hpp"
#include "plot/graphs/GraphList.hpp"
#include "plot/view/Basis.hpp"
#include "plot/view/PlotTransform.hpp"

#include <SFML/Graphics/Font.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/Text.hpp>
#include <SFML/Graphics/VertexArray.hpp>

#include <filesystem>
#include <optional>
#include <string>

namespace gc::plot {

/// How the basis vectors are shown on top of the plot.
struct BasisOverlay {
    bool are_vectors_visible = true;           ///< draw î and ĵ as arrows from the origin
    std::optional<BasisVector> active_vector;  ///< hovered or dragged: its handle is emphasised
};

/// Renders one frame of the plot: grid, axes, tick labels, curves, the
/// intersections of the curves, the basis vectors and the highlighted point
/// under the cursor. The curves come ready-made from a Scene; the renderer
/// only draws.
///
/// Everything is drawn in the coordinates of the current basis: the grid
/// consists of the lines u = const (parallel to ĵ) and v = const (parallel
/// to î). With the standard basis these are the usual vertical and
/// horizontal lines.
class PlotRenderer {
public:
    /// @param label_font font file used for the numbers along the axes.
    /// @throws sf::Exception if the font cannot be loaded.
    explicit PlotRenderer(const std::filesystem::path& label_font);

    /// Draws everything inside the viewport's canvas. @p scene must be up to
    /// date for @p graphs and @p transform (Scene::update()).
    void draw(sf::RenderTarget& target, const PlotTransform& transform, const GraphList& graphs,
              const Scene& scene, const std::optional<CurvePoint>& highlight,
              const BasisOverlay& overlay) const;

    /// The colors to draw with from now on; light until set. @p theme must
    /// outlive the renderer (plot::light_canvas and plot::dark_canvas do).
    void set_theme(const CanvasTheme& theme) { m_theme = &theme; }

    /// Physical pixels per logical point from now on (2 on Retina / 4K; 1
    /// until set): line widths, label sizes and gaps are multiplied by it.
    void set_pixel_scale(float pixel_scale) { m_pixel_scale = pixel_scale; }

private:
    /// A coordinate axis of the basis: u (along î) or v (along ĵ).
    enum class Axis { U, V };

    void draw_grid_lines(sf::RenderTarget& target, const PlotTransform& transform, Axis axis,
                         double step, sf::Color color) const;
    void draw_axes(sf::RenderTarget& target, const PlotTransform& transform) const;
    void draw_tick_labels(sf::RenderTarget& target, const PlotTransform& transform, Axis axis,
                          double step, const Scene& scene) const;
    void draw_origin_label(sf::RenderTarget& target, const PlotTransform& transform,
                           const Scene& scene) const;
    void draw_curves(sf::RenderTarget& target, const GraphList& graphs, const Scene& scene) const;
    void draw_intersections(sf::RenderTarget& target, const Scene& scene) const;
    void draw_basis_vector(sf::RenderTarget& target, const PlotTransform& transform,
                           BasisVector basis_vector, bool is_active) const;
    void draw_highlight(sf::RenderTarget& target, const CurvePoint& point) const;

    /// Places @p label next to @p anchor, pushed away from it along the unit
    /// vector @p away_direction, and keeps it inside the canvas.
    void place_label(sf::Text& label, Vec2d anchor, Vec2d away_direction,
                     const sf::FloatRect& canvas) const;

    /// place_label(), but on the other side of @p anchor if an intersection
    /// marker of @p scene would cover the label on the first — unless one
    /// covers it there too.
    void place_label_clear_of_markers(sf::Text& label, Vec2d anchor, Vec2d away_direction,
                                      const sf::FloatRect& canvas, const Scene& scene) const;
    /// True if an intersection marker of @p scene overlaps @p label.
    [[nodiscard]] bool is_covered_by_marker(const sf::Text& label, const Scene& scene) const;

    /// Converts a size in logical points to physical pixels.
    [[nodiscard]] float to_pixels(float points) const { return points * m_pixel_scale; }

    [[nodiscard]] sf::Text make_label(const std::string& utf8, sf::Color color, float size) const;

    sf::Font m_font;
    float m_pixel_scale = 1.0f;
    const CanvasTheme* m_theme = &plot::light_canvas;
};

}  // namespace gc::plot
