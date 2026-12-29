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
    /// @param labelFont font file used for the numbers along the axes.
    /// @throws sf::Exception if the font cannot be loaded.
    explicit PlotRenderer(const std::filesystem::path& labelFont);

    /// Draws everything inside the viewport's canvas. @p scene must be up to
    /// date for @p graphs and @p transform (Scene::update()).
    void draw(sf::RenderTarget& target, const PlotTransform& transform, const GraphList& graphs,
              const Scene& scene, const std::optional<CurvePoint>& highlight,
              const BasisOverlay& overlay) const;

    /// The colors to draw with from now on; light until set. @p theme must
    /// outlive the renderer (kLightCanvas and kDarkCanvas do).
    void setTheme(const CanvasTheme& theme) { m_theme = &theme; }

    /// Physical pixels per logical point from now on (2 on Retina / 4K; 1
    /// until set): line widths, label sizes and gaps are multiplied by it.
    void setPixelScale(float pixelScale) { m_pixelScale = pixelScale; }

private:
    /// A coordinate axis of the basis: u (along î) or v (along ĵ).
    enum class Axis { U, V };

    void drawGridLines(sf::RenderTarget& target, const PlotTransform& transform, Axis axis,
                       double step, sf::Color color) const;
    void drawAxes(sf::RenderTarget& target, const PlotTransform& transform) const;
    void drawTickLabels(sf::RenderTarget& target, const PlotTransform& transform, Axis axis,
                        double step, const Scene& scene) const;
    void drawOriginLabel(sf::RenderTarget& target, const PlotTransform& transform, const Scene& scene) const;
    void drawCurves(sf::RenderTarget& target, const GraphList& graphs, const Scene& scene) const;
    void drawIntersections(sf::RenderTarget& target, const Scene& scene) const;
    void drawBasisVector(sf::RenderTarget& target, const PlotTransform& transform,
                         BasisVector basis_vector, bool is_active) const;
    void drawHighlight(sf::RenderTarget& target, const CurvePoint& point) const;

    /// Places @p label next to @p anchor, pushed away from it along the unit
    /// vector @p away_direction, and keeps it inside the canvas.
    void placeLabel(sf::Text& label, Vec2d anchor, Vec2d away_direction,
                    const sf::FloatRect& canvas) const;

    /// placeLabel(), but on the other side of @p anchor if an intersection
    /// marker of @p scene would cover the label on the first — unless one
    /// covers it there too.
    void placeLabelClearOfMarkers(sf::Text& label, Vec2d anchor, Vec2d away_direction,
                                  const sf::FloatRect& canvas, const Scene& scene) const;
    /// True if an intersection marker of @p scene overlaps @p label.
    [[nodiscard]] bool isCoveredByMarker(const sf::Text& label, const Scene& scene) const;

    /// Converts a size in logical points to physical pixels.
    [[nodiscard]] float to_pixels(float points) const { return points * m_pixelScale; }

    [[nodiscard]] sf::Text makeLabel(const std::string& utf8, sf::Color color, float size) const;

    sf::Font m_font;
    float m_pixelScale = 1.0f;
    const CanvasTheme* m_theme = &kLightCanvas;
};

}  // namespace gc::plot
