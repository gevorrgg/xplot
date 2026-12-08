#pragma once

/// @file PlotRenderer.hpp
/// @brief Draws the coordinate plane and all curves with SFML.

#include "plot/GraphList.hpp"
#include "plot/Picking.hpp"
#include "plot/Viewport.hpp"

#include <SFML/Graphics/Font.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/Text.hpp>

#include <filesystem>
#include <optional>
#include <string>

namespace gc::plot {

/// Renders one frame of the plot: grid, axes, tick labels, curves and the
/// highlighted point under the cursor.
class PlotRenderer {
public:
    /// @param labelFont  font file used for the numbers along the axes.
    /// @param pixelScale physical pixels per logical point (2 on Retina / 4K);
    ///                   line widths, label sizes and gaps are multiplied by it.
    /// @throws sf::Exception if the font cannot be loaded.
    PlotRenderer(const std::filesystem::path& labelFont, float pixelScale);

    /// Draws everything inside the viewport's canvas.
    void draw(sf::RenderTarget& target, const Viewport& viewport, const GraphList& graphs,
              const std::optional<CurvePoint>& highlight) const;

private:
    void drawGridLines(sf::RenderTarget& target, const Viewport& viewport, double step,
                       sf::Color color) const;
    void drawAxes(sf::RenderTarget& target, const Viewport& viewport) const;
    void drawTickLabels(sf::RenderTarget& target, const Viewport& viewport, double step) const;
    void drawCurves(sf::RenderTarget& target, const Viewport& viewport, const GraphList& graphs) const;
    void drawHighlight(sf::RenderTarget& target, const CurvePoint& point) const;

    /// Converts a size in logical points to physical pixels.
    [[nodiscard]] float px(float points) const { return points * m_pixelScale; }

    sf::Text makeLabel(const std::string& utf8) const;

    sf::Font m_font;
    float m_pixelScale;
};

}  // namespace gc::plot
