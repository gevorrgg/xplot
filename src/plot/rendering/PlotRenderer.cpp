#include "plot/rendering/PlotRenderer.hpp"

#include "plot/Palette.hpp"
#include "plot/geometry/LineClipping.hpp"
#include "plot/geometry/Polyline.hpp"
#include "plot/rendering/GridSpacing.hpp"

#include <SFML/Graphics/CircleShape.hpp>
#include <SFML/Graphics/ConvexShape.hpp>

#include <algorithm>
#include <array>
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
constexpr float kIntersectionRadius = 4.0f;
constexpr float kIntersectionRing = 2.0f;
constexpr float kVectorWidth = 3.0f;
constexpr float kVectorHeadLength = 15.0f;
constexpr float kVectorLabelSize = 17.0f;
constexpr float kHandleRadius = 13.0f;

/// Guards against drawing millions of lines if something goes wrong.
constexpr long long kMaxLinesPerFamily = 2000;

/// Centre of the pixel containing @p coordinate: crisp 1-pixel lines.
double pixelCenter(double coordinate) { return std::floor(coordinate) + 0.5; }

/// Integer multiples k of @p step with k·step inside [from, to].
struct MultipleRange {
    long long first;
    long long last;
};

MultipleRange multiplesWithin(double from, double to, double step) {
    const auto first = static_cast<long long>(std::ceil(from / step));
    const auto last = static_cast<long long>(std::floor(to / step));
    return {first, std::min(last, first + kMaxLinesPerFamily)};
}

Vec2d normalized(Vec2d v) {
    const double length = v.length();
    return length > 0.0 ? v / length : Vec2d{};
}

sf::FloatRect inset(const sf::FloatRect& rect, float by) {
    return {rect.position + sf::Vector2f(by, by), rect.size - sf::Vector2f(2.0f * by, 2.0f * by)};
}

/// A grid line on screen: the point where it crosses the other axis and
/// the screen step for one unit along it.
struct ScreenLine {
    Vec2d point;
    Vec2d direction;
};

/// The line u = value (@p constantU) or v = value.
///
/// u = value is the set { (value, t) : t ∈ ℝ }: it crosses the u axis at
/// (value, 0) and runs along ĵ. Likewise v = value runs along î.
ScreenLine gridLine(const PlotTransform& transform, bool constantU, double value) {
    if (constantU) return {transform.toScreenExact({value, 0.0}), transform.screenDelta({0.0, 1.0})};
    return {transform.toScreenExact({0.0, value}), transform.screenDelta({1.0, 0.0})};
}

}  // namespace

PlotRenderer::PlotRenderer(const std::filesystem::path& labelFont) : m_font(labelFont) {}

sf::Text PlotRenderer::makeLabel(const std::string& utf8, sf::Color color, float size) const {
    // Glyphs are rasterised at the physical size, so labels stay sharp on
    // high-resolution screens.
    sf::Text text(m_font, sf::String::fromUtf8(utf8.begin(), utf8.end()),
                  static_cast<unsigned>(std::lround(px(size))));
    text.setFillColor(color);
    text.setOutlineColor(m_theme->labelHalo);
    text.setOutlineThickness(px(kLabelHalo));
    return text;
}

void PlotRenderer::draw(sf::RenderTarget& target, const PlotTransform& transform,
                        const GraphList& graphs, const Scene& scene,
                        const std::optional<CurvePoint>& highlight, const BasisOverlay& overlay) const {
    // Each family of lines gets its own step, chosen from the real distance
    // between neighbouring lines on screen. For a skewed or stretched basis
    // the two differ, and neither equals the length of î or ĵ.
    const GridSpacing uSpacing =
        chooseGridSpacing(transform.pixelsBetweenULines(), px(kMinMajorGridSpacing));
    const GridSpacing vSpacing =
        chooseGridSpacing(transform.pixelsBetweenVLines(), px(kMinMajorGridSpacing));

    drawGridLines(target, transform, Axis::U, uSpacing.minor, m_theme->minorGrid);
    drawGridLines(target, transform, Axis::V, vSpacing.minor, m_theme->minorGrid);
    drawGridLines(target, transform, Axis::U, uSpacing.major, m_theme->majorGrid);
    drawGridLines(target, transform, Axis::V, vSpacing.major, m_theme->majorGrid);
    drawAxes(target, transform);
    drawTickLabels(target, transform, Axis::U, uSpacing.major, scene);
    drawTickLabels(target, transform, Axis::V, vSpacing.major, scene);
    drawOriginLabel(target, transform, scene);
    drawCurves(target, graphs, scene);
    drawIntersections(target, scene);

    if (overlay.are_vectors_visible) {
        for (const BasisVector basis_vector : {BasisVector::I, BasisVector::J}) {
            drawBasisVector(target, transform, basis_vector, overlay.active_vector == basis_vector);
        }
    }
    if (highlight) drawHighlight(target, *highlight);
}

void PlotRenderer::drawGridLines(sf::RenderTarget& target, const PlotTransform& transform,
                                 Axis axis, double step, sf::Color color) const {
    const sf::FloatRect& canvas = transform.viewport().canvas();
    const CoordinateRange range = transform.visibleRange();
    const bool constantU = axis == Axis::U;
    const auto [first, last] = constantU ? multiplesWithin(range.uMin, range.uMax, step)
                                         : multiplesWithin(range.vMin, range.vMax, step);

    sf::VertexArray lines(sf::PrimitiveType::Lines);
    for (long long k = first; k <= last; ++k) {
        ScreenLine line = gridLine(transform, constantU, static_cast<double>(k) * step);

        // Axis-parallel lines are snapped to pixel centres to stay crisp.
        if (line.direction.x == 0.0) line.point.x = pixelCenter(line.point.x);
        if (line.direction.y == 0.0) line.point.y = pixelCenter(line.point.y);

        const auto visible = clipLine(line.point, line.direction, canvas);
        if (!visible) continue;
        lines.append({sf::Vector2f(line.point + line.direction * visible->from), color});
        lines.append({sf::Vector2f(line.point + line.direction * visible->to), color});
    }
    target.draw(lines);
}

void PlotRenderer::drawAxes(sf::RenderTarget& target, const PlotTransform& transform) const {
    const sf::FloatRect& canvas = transform.viewport().canvas();
    const Vec2d origin = transform.toScreenExact({0.0, 0.0});

    sf::VertexArray triangles(sf::PrimitiveType::Triangles);
    for (const Vec2d direction : {transform.screenDelta({1.0, 0.0}), transform.screenDelta({0.0, 1.0})}) {
        const auto visible = clipLine(origin, direction, canvas);
        if (!visible) continue;
        const std::array ends{sf::Vector2f(origin + direction * visible->from),
                              sf::Vector2f(origin + direction * visible->to)};
        appendThickPolyline(triangles, ends, px(kAxisWidth), m_theme->axis);
    }
    target.draw(triangles);
}

void PlotRenderer::placeLabel(sf::Text& label, Vec2d anchor, Vec2d away,
                              const sf::FloatRect& canvas) const {
    const sf::FloatRect box = label.getLocalBounds();
    const Vec2d half{box.size.x / 2.0, box.size.y / 2.0};

    // Distance from the centre of the box to its edge in direction `away`
    // (the support function of a rectangle), so the gap is the same
    // whichever way the label is pushed.
    const double reach = half.x * std::abs(away.x) + half.y * std::abs(away.y);
    Vec2d center = anchor + away * (px(kLabelGap) + reach);

    const sf::FloatRect area = inset(canvas, px(kLabelMargin));
    center.x = std::clamp(center.x, area.position.x + half.x, area.position.x + area.size.x - half.x);
    center.y = std::clamp(center.y, area.position.y + half.y, area.position.y + area.size.y - half.y);

    label.setPosition(sf::Vector2f(center - half) - box.position);
}

bool PlotRenderer::isCoveredByMarker(const sf::Text& label, const Scene& scene) const {
    // The label's box with its halo, against the marker's ring.
    const sf::FloatRect box = inset(label.getGlobalBounds(), -px(kLabelHalo));
    const float reach = px(kIntersectionRadius + kIntersectionRing);
    return std::ranges::any_of(scene.intersections(), [&](const Intersection& point) {
        const sf::Vector2f nearest{std::clamp(point.screen.x, box.position.x, box.position.x + box.size.x),
                                   std::clamp(point.screen.y, box.position.y, box.position.y + box.size.y)};
        return (point.screen - nearest).length() < reach;
    });
}

void PlotRenderer::placeLabelClearOfMarkers(sf::Text& label, Vec2d anchor, Vec2d away, const sf::FloatRect& canvas,
                                            const Scene& scene) const {
    placeLabel(label, anchor, away, canvas);
    if (!isCoveredByMarker(label, scene)) return;
    const sf::Vector2f first = label.getPosition();
    placeLabel(label, anchor, -away, canvas);
    if (isCoveredByMarker(label, scene)) label.setPosition(first);  // covered either way: keep the usual side
}

void PlotRenderer::drawTickLabels(sf::RenderTarget& target, const PlotTransform& transform,
                                  Axis axis, double step, const Scene& scene) const {
    // Labels stay in the focus: when an axis scrolls away they slide to the
    // edge the user can see, not under a floating sidebar.
    const sf::FloatRect& focus = transform.viewport().focus();
    const sf::FloatRect labelArea = inset(focus, px(kLabelMargin));
    const CoordinateRange range = transform.visibleRange();
    const bool constantU = axis == Axis::U;
    const auto [first, last] = constantU ? multiplesWithin(range.uMin, range.uMax, step)
                                         : multiplesWithin(range.vMin, range.vMax, step);

    // Labels of the u axis sit on its −v side ("below"), those of the v axis
    // on its −u side ("left"): with the standard basis, the usual places
    // under the x axis and left of the y axis.
    const Vec2d away = normalized(constantU ? -transform.screenDelta({0.0, 1.0})
                                            : -transform.screenDelta({1.0, 0.0}));

    // The axis these labels number: v = 0 for the u labels, u = 0 for the v ones.
    const ScreenLine axisLine = gridLine(transform, !constantU, 0.0);
    const bool axisOnScreen = clipLine(axisLine.point, axisLine.direction, labelArea).has_value();

    for (long long k = first; k <= last; ++k) {
        if (k == 0) continue;  // the origin gets a single label
        const double value = static_cast<double>(k) * step;
        const ScreenLine line = gridLine(transform, constantU, value);

        // The label belongs on the axis, where its grid line crosses it
        // (t = 0). When the axis has scrolled away, it slides along the grid
        // line to the nearest point still on screen. While the axis is in
        // view, a crossing off screen gets no label: in a rotated or sheared
        // basis its grid line may still cross the screen, and the label
        // would land at an edge, far from the axis it numbers.
        const auto visible = clipLine(line.point, line.direction, labelArea);
        if (!visible) continue;
        const bool crossingOnScreen = visible->from <= 0.0 && 0.0 <= visible->to;
        if (axisOnScreen && !crossingOnScreen) continue;
        const double t = std::clamp(0.0, visible->from, visible->to);

        sf::Text label = makeLabel(formatTickLabel(value, step), m_theme->label, kLabelSize);
        placeLabelClearOfMarkers(label, line.point + line.direction * t, away, focus, scene);
        target.draw(label);
    }
}

void PlotRenderer::drawOriginLabel(sf::RenderTarget& target, const PlotTransform& transform,
                                   const Scene& scene) const {
    const sf::FloatRect area = inset(transform.viewport().focus(), px(kLabelMargin));
    Vec2d origin = transform.toScreenExact({0.0, 0.0});
    origin.x = std::clamp<double>(origin.x, area.position.x, area.position.x + area.size.x);
    origin.y = std::clamp<double>(origin.y, area.position.y, area.position.y + area.size.y);

    // Between the −u and −v half-axes: the lower left corner, normally.
    const Vec2d away = normalized(normalized(-transform.screenDelta({1.0, 0.0})) +
                                  normalized(-transform.screenDelta({0.0, 1.0})));

    sf::Text zero = makeLabel("0", m_theme->label, kLabelSize);
    placeLabelClearOfMarkers(zero, origin, away, transform.viewport().focus(), scene);
    target.draw(zero);
}

void PlotRenderer::drawCurves(sf::RenderTarget& target, const GraphList& graphs,
                              const Scene& scene) const {
    // In list order, so later graphs are drawn on top of earlier ones.
    for (const Graph& graph : graphs) {
        const SampledCurve* curve = scene.find_curve(graph.id());
        if (curve == nullptr) continue;

        sf::VertexArray triangles(sf::PrimitiveType::Triangles);
        for (const ScreenPolyline& piece : curve->pieces) {
            appendThickPolyline(triangles, piece, px(kCurveWidth),
                                m_theme->adapt_curve_color(graph.color()));
        }
        target.draw(triangles);
    }
}

void PlotRenderer::drawIntersections(sf::RenderTarget& target, const Scene& scene) const {
    // Hollow rings: they mark the point without hiding the curves' colors.
    const float radius = px(kIntersectionRadius);
    sf::CircleShape marker(radius, 24);
    marker.setOrigin({radius, radius});
    marker.setFillColor(m_theme->intersectionFill);
    marker.setOutlineThickness(px(kIntersectionRing));
    for (const Intersection& point : scene.intersections()) {
        marker.setOutlineColor(point.ring ? m_theme->adapt_curve_color(*point.ring)
                                          : m_theme->intersection);
        marker.setPosition(point.screen);
        target.draw(marker);
    }
}

void PlotRenderer::drawBasisVector(sf::RenderTarget& target, const PlotTransform& transform,
                                   BasisVector basis_vector, bool active) const {
    const sf::Color color = basis_vector == BasisVector::I ? m_theme->basisI : m_theme->basisJ;
    const sf::Vector2f origin = transform.toScreen({0.0, 0.0});
    const sf::Vector2f tip = locate_basis_vector_tip(transform, basis_vector);
    const sf::Vector2f arrow = tip - origin;
    const float length = arrow.length();
    if (length < 1.0f) return;

    const sf::Vector2f direction = arrow / length;
    const sf::Vector2f normal{-direction.y, direction.x};

    if (active) {
        const float radius = px(kHandleRadius);
        sf::CircleShape handle(radius);
        handle.setOrigin({radius, radius});
        handle.setPosition(tip);
        handle.setFillColor(sf::Color(color.r, color.g, color.b, 45));
        handle.setOutlineColor(sf::Color(color.r, color.g, color.b, 150));
        handle.setOutlineThickness(px(1.5f));
        target.draw(handle);
    }

    // Shaft and head; the head shrinks for very short vectors.
    const float headLength = std::min(px(kVectorHeadLength), 0.45f * length);
    const float headHalfWidth = 0.42f * headLength;
    const sf::Vector2f headBase = tip - direction * headLength;

    sf::VertexArray shaft(sf::PrimitiveType::Triangles);
    const std::array points{origin, headBase + direction * (0.2f * headLength)};
    appendThickPolyline(shaft, points, px(kVectorWidth), color);
    target.draw(shaft);

    sf::ConvexShape head(3);
    head.setPoint(0, tip);
    head.setPoint(1, headBase + normal * headHalfWidth);
    head.setPoint(2, headBase - normal * headHalfWidth);
    head.setFillColor(color);
    target.draw(head);

    // "î" / "ĵ" just beyond the tip.
    sf::Text name = makeLabel(basis_vector == BasisVector::I ? "î" : "ĵ", color, kVectorLabelSize);
    name.setStyle(sf::Text::Bold);
    placeLabel(name, Vec2d(tip), Vec2d(direction), transform.viewport().canvas());
    target.draw(name);
}

void PlotRenderer::drawHighlight(sf::RenderTarget& target, const CurvePoint& point) const {
    const float radius = px(kHighlightRadius);
    sf::CircleShape dot(radius);
    dot.setOrigin({radius, radius});
    dot.setPosition(point.screen);
    // A curve point in its curve's color; an intersection in the marker color.
    dot.setFillColor(point.color ? m_theme->adapt_curve_color(*point.color)
                                 : m_theme->intersection);
    dot.setOutlineColor(m_theme->intersectionFill);
    dot.setOutlineThickness(px(kHighlightOutline));
    target.draw(dot);
}

}  // namespace gc::plot
