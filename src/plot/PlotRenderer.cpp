#include "plot/PlotRenderer.hpp"

#include "plot/CurveSampler.hpp"
#include "plot/GridSpacing.hpp"
#include "plot/Palette.hpp"
#include "plot/Polyline.hpp"

#include <SFML/Graphics/CircleShape.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/Text.hpp>
#include <SFML/Graphics/VertexArray.hpp>

#include <algorithm>
#include <cmath>

namespace gc::plot {
namespace {

// Sizes in logical points; multiplied by the pixel scale when drawing.
constexpr float kCurveWidth = 3.0f;
constexpr float kAxisWidth = 1.5f;
constexpr float kLabelSize = 13.0f;
constexpr float kLabelHalo = 3.0f;
constexpr float kLabelGap = 6.0f;
constexpr float kLabelMargin = 4.0f;
constexpr float kMinMajorGridSpacing = 90.0f;
constexpr float kHighlightRadius = 5.5f;
constexpr float kHighlightOutline = 2.5f;

/// Guards against drawing millions of lines if something goes wrong.
constexpr long long kMaxLinesPerAxis = 2000;

/// Centre of the pixel containing @p coordinate: crisp 1-pixel lines.
float pixelCenter(double coordinate) {
    return static_cast<float>(std::floor(coordinate)) + 0.5f;
}

/// Integer multiples k of @p step with k·step inside [from, to].
struct LineRange {
    long long first;
    long long last;
};

LineRange multiplesWithin(double from, double to, double step) {
    const auto first = static_cast<long long>(std::ceil(from / step));
    const auto last = static_cast<long long>(std::floor(to / step));
    return {first, std::min(last, first + kMaxLinesPerAxis)};
}

}  // namespace

PlotRenderer::PlotRenderer(const std::filesystem::path& labelFont, float pixelScale)
    : m_font(labelFont), m_pixelScale(pixelScale) {}

sf::Text PlotRenderer::makeLabel(const std::string& utf8) const {
    // Glyphs are rasterised at the physical size, so labels stay sharp on
    // high-resolution screens.
    const auto size = static_cast<unsigned>(std::lround(px(kLabelSize)));
    sf::Text text(m_font, sf::String::fromUtf8(utf8.begin(), utf8.end()), size);
    text.setFillColor(canvas::kLabel);
    text.setOutlineColor(canvas::kLabelHalo);
    text.setOutlineThickness(px(kLabelHalo));
    return text;
}

void PlotRenderer::draw(sf::RenderTarget& target, const Viewport& viewport, const GraphList& graphs,
                        const std::optional<CurvePoint>& highlight) const {
    const GridSpacing spacing = chooseGridSpacing(viewport.scale(), px(kMinMajorGridSpacing));

    drawGridLines(target, viewport, spacing.minor, canvas::kMinorGrid);
    drawGridLines(target, viewport, spacing.major, canvas::kMajorGrid);
    drawAxes(target, viewport);
    drawTickLabels(target, viewport, spacing.major);
    drawCurves(target, viewport, graphs);
    if (highlight) drawHighlight(target, *highlight);
}

void PlotRenderer::drawGridLines(sf::RenderTarget& target, const Viewport& viewport, double step,
                                 sf::Color color) const {
    const sf::FloatRect& canvas = viewport.canvas();
    const WorldBounds bounds = viewport.visibleBounds();
    const float top = canvas.position.y;
    const float bottom = canvas.position.y + canvas.size.y;
    const float left = canvas.position.x;
    const float right = canvas.position.x + canvas.size.x;

    sf::VertexArray lines(sf::PrimitiveType::Lines);

    const auto [firstX, lastX] = multiplesWithin(bounds.left, bounds.right, step);
    for (long long k = firstX; k <= lastX; ++k) {
        const float x = pixelCenter(viewport.toScreenX(static_cast<double>(k) * step));
        lines.append({{x, top}, color});
        lines.append({{x, bottom}, color});
    }

    const auto [firstY, lastY] = multiplesWithin(bounds.bottom, bounds.top, step);
    for (long long k = firstY; k <= lastY; ++k) {
        const float y = pixelCenter(viewport.toScreenY(static_cast<double>(k) * step));
        lines.append({{left, y}, color});
        lines.append({{right, y}, color});
    }

    target.draw(lines);
}

void PlotRenderer::drawAxes(sf::RenderTarget& target, const Viewport& viewport) const {
    const sf::FloatRect& canvas = viewport.canvas();

    const auto originX = static_cast<float>(viewport.toScreenX(0.0));
    if (originX >= canvas.position.x && originX <= canvas.position.x + canvas.size.x) {
        sf::RectangleShape axis({px(kAxisWidth), canvas.size.y});
        axis.setPosition({originX - px(kAxisWidth) / 2.0f, canvas.position.y});
        axis.setFillColor(canvas::kAxis);
        target.draw(axis);
    }

    const auto originY = static_cast<float>(viewport.toScreenY(0.0));
    if (originY >= canvas.position.y && originY <= canvas.position.y + canvas.size.y) {
        sf::RectangleShape axis({canvas.size.x, px(kAxisWidth)});
        axis.setPosition({canvas.position.x, originY - px(kAxisWidth) / 2.0f});
        axis.setFillColor(canvas::kAxis);
        target.draw(axis);
    }
}

void PlotRenderer::drawTickLabels(sf::RenderTarget& target, const Viewport& viewport,
                                  double step) const {
    const sf::FloatRect& canvas = viewport.canvas();
    const WorldBounds bounds = viewport.visibleBounds();
    const float left = canvas.position.x;
    const float right = canvas.position.x + canvas.size.x;
    const float top = canvas.position.y;
    const float bottom = canvas.position.y + canvas.size.y;

    // Labels follow the axes but stay on screen when an axis scrolls away.
    const float gap = px(kLabelGap);
    const float margin = px(kLabelMargin);
    const float lineHeight = px(kLabelSize) + 2.0f * margin;
    const float xLabelsTop = std::clamp(static_cast<float>(viewport.toScreenY(0.0)) + gap,
                                        top + margin, bottom - lineHeight);
    const auto axisX = static_cast<float>(viewport.toScreenX(0.0));

    const auto placeLeftOfAxis = [&](float width) {
        return std::clamp(axisX - gap - width, left + margin, right - width - margin);
    };

    // Along the X axis: centred under each grid line.
    const auto [firstX, lastX] = multiplesWithin(bounds.left, bounds.right, step);
    for (long long k = firstX; k <= lastX; ++k) {
        if (k == 0) continue;
        const double value = static_cast<double>(k) * step;
        sf::Text label = makeLabel(formatTickLabel(value, step));
        const sf::FloatRect box = label.getLocalBounds();
        label.setPosition({static_cast<float>(viewport.toScreenX(value)) - box.size.x / 2.0f -
                               box.position.x,
                           xLabelsTop});
        target.draw(label);
    }

    // Along the Y axis: right-aligned, vertically centred on each grid line.
    const auto [firstY, lastY] = multiplesWithin(bounds.bottom, bounds.top, step);
    for (long long k = firstY; k <= lastY; ++k) {
        if (k == 0) continue;
        const double value = static_cast<double>(k) * step;
        sf::Text label = makeLabel(formatTickLabel(value, step));
        const sf::FloatRect box = label.getLocalBounds();
        label.setPosition({placeLeftOfAxis(box.size.x) - box.position.x,
                           static_cast<float>(viewport.toScreenY(value)) - box.size.y / 2.0f -
                               box.position.y});
        target.draw(label);
    }

    // The origin gets a single "0" in the lower-left corner of the axes.
    sf::Text zero = makeLabel("0");
    const sf::FloatRect box = zero.getLocalBounds();
    zero.setPosition({placeLeftOfAxis(box.size.x) - box.position.x, xLabelsTop});
    target.draw(zero);
}

void PlotRenderer::drawCurves(sf::RenderTarget& target, const Viewport& viewport,
                              const GraphList& graphs) const {
    for (const Graph& graph : graphs) {
        if (!graph.isPlottable()) continue;

        sf::VertexArray triangles(sf::PrimitiveType::Triangles);
        for (const ScreenPolyline& piece : sampleCurve(graph, viewport)) {
            appendThickPolyline(triangles, piece, px(kCurveWidth), graph.color());
        }
        target.draw(triangles);
    }
}

void PlotRenderer::drawHighlight(sf::RenderTarget& target, const CurvePoint& point) const {
    const float radius = px(kHighlightRadius);
    sf::CircleShape dot(radius);
    dot.setOrigin({radius, radius});
    dot.setPosition(point.screen);
    dot.setFillColor(point.color);
    dot.setOutlineColor(sf::Color::White);
    dot.setOutlineThickness(px(kHighlightOutline));
    target.draw(dot);
}

}  // namespace gc::plot
