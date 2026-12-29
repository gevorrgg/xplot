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
double snap_to_pixel_center(double coordinate) {
    return std::floor(coordinate) + 0.5;
}

/// Integer multiples k of @p step with k·step inside [from, to].
struct MultipleRange {
    long long first;
    long long last;
};

MultipleRange find_multiples_within(double from, double to, double step) {
    const auto first = static_cast<long long>(std::ceil(from / step));
    const auto last = static_cast<long long>(std::floor(to / step));
    return {first, std::min(last, first + kMaxLinesPerFamily)};
}

Vec2d normalize(Vec2d vector) {
    const double length = vector.length();
    return length > 0.0 ? vector / length : Vec2d{};
}

sf::FloatRect shrink_rect(const sf::FloatRect& rect, float margin) {
    return {rect.position + sf::Vector2f(margin, margin),
            rect.size - sf::Vector2f(2.0f * margin, 2.0f * margin)};
}

/// A grid line on screen: the point where it crosses the other axis and
/// the screen step for one unit along it.
struct ScreenLine {
    Vec2d point;
    Vec2d direction;
};

/// The line u = coordinate (@p is_constant_u) or v = coordinate.
///
/// u = coordinate is the set { (coordinate, t) : t ∈ ℝ }: it crosses the u axis at
/// (coordinate, 0) and runs along ĵ. Likewise v = coordinate runs along î.
ScreenLine make_grid_line(const PlotTransform& transform, bool is_constant_u, double coordinate) {
    if (is_constant_u)
        return {transform.toScreenExact({coordinate, 0.0}), transform.screenDelta({0.0, 1.0})};
    return {transform.toScreenExact({0.0, coordinate}), transform.screenDelta({1.0, 0.0})};
}

}  // namespace

PlotRenderer::PlotRenderer(const std::filesystem::path& labelFont) : m_font(labelFont) {}

sf::Text PlotRenderer::makeLabel(const std::string& utf8, sf::Color color, float size) const {
    // Glyphs are rasterised at the physical size, so labels stay sharp on
    // high-resolution screens.
    sf::Text text(m_font, sf::String::fromUtf8(utf8.begin(), utf8.end()),
                  static_cast<unsigned>(std::lround(to_pixels(size))));
    text.setFillColor(color);
    text.setOutlineColor(m_theme->labelHalo);
    text.setOutlineThickness(to_pixels(kLabelHalo));
    return text;
}

void PlotRenderer::draw(sf::RenderTarget& target, const PlotTransform& transform,
                        const GraphList& graphs, const Scene& scene,
                        const std::optional<CurvePoint>& highlight, const BasisOverlay& overlay) const {
    // Each family of lines gets its own step, chosen from the real distance
    // between neighbouring lines on screen. For a skewed or stretched basis
    // the two differ, and neither equals the length of î or ĵ.
    const GridSpacing uSpacing =
        chooseGridSpacing(transform.pixelsBetweenULines(), to_pixels(kMinMajorGridSpacing));
    const GridSpacing vSpacing =
        chooseGridSpacing(transform.pixelsBetweenVLines(), to_pixels(kMinMajorGridSpacing));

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
    const bool is_constant_u = axis == Axis::U;
    const auto [first, last] = is_constant_u ? find_multiples_within(range.uMin, range.uMax, step)
                                             : find_multiples_within(range.vMin, range.vMax, step);

    sf::VertexArray lines(sf::PrimitiveType::Lines);
    for (long long multiple = first; multiple <= last; ++multiple) {
        ScreenLine line =
            make_grid_line(transform, is_constant_u, static_cast<double>(multiple) * step);

        // Axis-parallel lines are snapped to pixel centres to stay crisp.
        if (line.direction.x == 0.0) line.point.x = snap_to_pixel_center(line.point.x);
        if (line.direction.y == 0.0) line.point.y = snap_to_pixel_center(line.point.y);

        const auto visible_part = clipLine(line.point, line.direction, canvas);
        if (!visible_part) continue;
        lines.append({sf::Vector2f(line.point + line.direction * visible_part->from), color});
        lines.append({sf::Vector2f(line.point + line.direction * visible_part->to), color});
    }
    target.draw(lines);
}

void PlotRenderer::drawAxes(sf::RenderTarget& target, const PlotTransform& transform) const {
    const sf::FloatRect& canvas = transform.viewport().canvas();
    const Vec2d origin = transform.toScreenExact({0.0, 0.0});

    sf::VertexArray triangles(sf::PrimitiveType::Triangles);
    for (const Vec2d direction : {transform.screenDelta({1.0, 0.0}), transform.screenDelta({0.0, 1.0})}) {
        const auto visible_part = clipLine(origin, direction, canvas);
        if (!visible_part) continue;
        const std::array ends{sf::Vector2f(origin + direction * visible_part->from),
                              sf::Vector2f(origin + direction * visible_part->to)};
        appendThickPolyline(triangles, ends, to_pixels(kAxisWidth), m_theme->axis);
    }
    target.draw(triangles);
}

void PlotRenderer::placeLabel(sf::Text& label, Vec2d anchor, Vec2d away_direction,
                              const sf::FloatRect& canvas) const {
    const sf::FloatRect label_bounds = label.getLocalBounds();
    const Vec2d half_size{label_bounds.size.x / 2.0, label_bounds.size.y / 2.0};

    // Distance from the centre of the box to its edge in direction `away_direction`
    // (the support function of a rectangle), so the gap is the same
    // whichever way the label is pushed.
    const double label_extent =
        half_size.x * std::abs(away_direction.x) + half_size.y * std::abs(away_direction.y);
    Vec2d center = anchor + away_direction * (to_pixels(kLabelGap) + label_extent);

    const sf::FloatRect area = shrink_rect(canvas, to_pixels(kLabelMargin));
    center.x = std::clamp(center.x, area.position.x + half_size.x,
                          area.position.x + area.size.x - half_size.x);
    center.y = std::clamp(center.y, area.position.y + half_size.y,
                          area.position.y + area.size.y - half_size.y);

    label.setPosition(sf::Vector2f(center - half_size) - label_bounds.position);
}

bool PlotRenderer::isCoveredByMarker(const sf::Text& label, const Scene& scene) const {
    // The label's box with its halo, against the marker's ring.
    const sf::FloatRect label_bounds = shrink_rect(label.getGlobalBounds(), -to_pixels(kLabelHalo));
    const float marker_radius = to_pixels(kIntersectionRadius + kIntersectionRing);
    return std::ranges::any_of(scene.intersections(), [&](const Intersection& point) {
        const sf::Vector2f nearest{std::clamp(point.screen.x, label_bounds.position.x,
                                              label_bounds.position.x + label_bounds.size.x),
                                   std::clamp(point.screen.y, label_bounds.position.y,
                                              label_bounds.position.y + label_bounds.size.y)};
        return (point.screen - nearest).length() < marker_radius;
    });
}

void PlotRenderer::placeLabelClearOfMarkers(sf::Text& label, Vec2d anchor, Vec2d away_direction,
                                            const sf::FloatRect& canvas, const Scene& scene) const {
    placeLabel(label, anchor, away_direction, canvas);
    if (!isCoveredByMarker(label, scene)) return;
    const sf::Vector2f first = label.getPosition();
    placeLabel(label, anchor, -away_direction, canvas);
    if (isCoveredByMarker(label, scene)) label.setPosition(first);  // covered either way: keep the usual side
}

void PlotRenderer::drawTickLabels(sf::RenderTarget& target, const PlotTransform& transform,
                                  Axis axis, double step, const Scene& scene) const {
    // Labels stay in the focus: when an axis scrolls away they slide to the
    // edge the user can see, not under a floating sidebar.
    const sf::FloatRect& visible_area = transform.viewport().focus();
    const sf::FloatRect labelArea = shrink_rect(visible_area, to_pixels(kLabelMargin));
    const CoordinateRange range = transform.visibleRange();
    const bool is_constant_u = axis == Axis::U;
    const auto [first, last] = is_constant_u ? find_multiples_within(range.uMin, range.uMax, step)
                                             : find_multiples_within(range.vMin, range.vMax, step);

    // Labels of the u axis sit on its −v side ("below"), those of the v axis
    // on its −u side ("left"): with the standard basis, the usual places
    // under the x axis and left of the y axis.
    const Vec2d away_direction = normalize(is_constant_u ? -transform.screenDelta({0.0, 1.0})
                                                         : -transform.screenDelta({1.0, 0.0}));

    // The axis these labels number: v = 0 for the u labels, u = 0 for the v ones.
    const ScreenLine axisLine = make_grid_line(transform, !is_constant_u, 0.0);
    const bool is_axis_visible =
        clipLine(axisLine.point, axisLine.direction, labelArea).has_value();

    for (long long multiple = first; multiple <= last; ++multiple) {
        if (multiple == 0) continue;  // the origin gets a single label
        const double coordinate = static_cast<double>(multiple) * step;
        const ScreenLine line = make_grid_line(transform, is_constant_u, coordinate);

        // The label belongs on the axis, where its grid line crosses it
        // (t = 0). When the axis has scrolled away, it slides along the grid
        // line to the nearest point still on screen. While the axis is in
        // view, a crossing off screen gets no label: in a rotated or sheared
        // basis its grid line may still cross the screen, and the label
        // would land at an edge, far from the axis it numbers.
        const auto visible_part = clipLine(line.point, line.direction, labelArea);
        if (!visible_part) continue;
        const bool is_crossing_visible = visible_part->from <= 0.0 && 0.0 <= visible_part->to;
        if (is_axis_visible && !is_crossing_visible) continue;
        const double label_position = std::clamp(0.0, visible_part->from, visible_part->to);

        sf::Text label = makeLabel(formatTickLabel(coordinate, step), m_theme->label, kLabelSize);
        placeLabelClearOfMarkers(label, line.point + line.direction * label_position,
                                 away_direction, visible_area, scene);
        target.draw(label);
    }
}

void PlotRenderer::drawOriginLabel(sf::RenderTarget& target, const PlotTransform& transform,
                                   const Scene& scene) const {
    const sf::FloatRect area = shrink_rect(transform.viewport().focus(), to_pixels(kLabelMargin));
    Vec2d origin = transform.toScreenExact({0.0, 0.0});
    origin.x = std::clamp<double>(origin.x, area.position.x, area.position.x + area.size.x);
    origin.y = std::clamp<double>(origin.y, area.position.y, area.position.y + area.size.y);

    // Between the −u and −v half-axes: the lower left corner, normally.
    const Vec2d away_direction = normalize(normalize(-transform.screenDelta({1.0, 0.0})) +
                                           normalize(-transform.screenDelta({0.0, 1.0})));

    sf::Text label = makeLabel("0", m_theme->label, kLabelSize);
    placeLabelClearOfMarkers(label, origin, away_direction, transform.viewport().focus(), scene);
    target.draw(label);
}

void PlotRenderer::drawCurves(sf::RenderTarget& target, const GraphList& graphs,
                              const Scene& scene) const {
    // In list order, so later graphs are drawn on top of earlier ones.
    for (const Graph& graph : graphs) {
        const SampledCurve* curve = scene.find_curve(graph.id());
        if (curve == nullptr) continue;

        sf::VertexArray triangles(sf::PrimitiveType::Triangles);
        for (const ScreenPolyline& piece : curve->pieces) {
            appendThickPolyline(triangles, piece, to_pixels(kCurveWidth),
                                m_theme->adapt_curve_color(graph.color()));
        }
        target.draw(triangles);
    }
}

void PlotRenderer::drawIntersections(sf::RenderTarget& target, const Scene& scene) const {
    // Hollow rings: they mark the point without hiding the curves' colors.
    const float radius = to_pixels(kIntersectionRadius);
    sf::CircleShape marker(radius, 24);
    marker.setOrigin({radius, radius});
    marker.setFillColor(m_theme->intersectionFill);
    marker.setOutlineThickness(to_pixels(kIntersectionRing));
    for (const Intersection& point : scene.intersections()) {
        marker.setOutlineColor(point.ring ? m_theme->adapt_curve_color(*point.ring)
                                          : m_theme->intersection);
        marker.setPosition(point.screen);
        target.draw(marker);
    }
}

void PlotRenderer::drawBasisVector(sf::RenderTarget& target, const PlotTransform& transform,
                                   BasisVector basis_vector, bool is_active) const {
    const sf::Color color = basis_vector == BasisVector::I ? m_theme->basisI : m_theme->basisJ;
    const sf::Vector2f origin = transform.toScreen({0.0, 0.0});
    const sf::Vector2f tip = locate_basis_vector_tip(transform, basis_vector);
    const sf::Vector2f arrow = tip - origin;
    const float length = arrow.length();
    if (length < 1.0f) return;

    const sf::Vector2f direction = arrow / length;
    const sf::Vector2f normal{-direction.y, direction.x};

    if (is_active) {
        const float radius = to_pixels(kHandleRadius);
        sf::CircleShape handle(radius);
        handle.setOrigin({radius, radius});
        handle.setPosition(tip);
        handle.setFillColor(sf::Color(color.r, color.g, color.b, 45));
        handle.setOutlineColor(sf::Color(color.r, color.g, color.b, 150));
        handle.setOutlineThickness(to_pixels(1.5f));
        target.draw(handle);
    }

    // Shaft and head; the head shrinks for very short vectors.
    const float headLength = std::min(to_pixels(kVectorHeadLength), 0.45f * length);
    const float headHalfWidth = 0.42f * headLength;
    const sf::Vector2f headBase = tip - direction * headLength;

    sf::VertexArray arrow_shaft(sf::PrimitiveType::Triangles);
    const std::array points{origin, headBase + direction * (0.2f * headLength)};
    appendThickPolyline(arrow_shaft, points, to_pixels(kVectorWidth), color);
    target.draw(arrow_shaft);

    sf::ConvexShape arrow_head(3);
    arrow_head.setPoint(0, tip);
    arrow_head.setPoint(1, headBase + normal * headHalfWidth);
    arrow_head.setPoint(2, headBase - normal * headHalfWidth);
    arrow_head.setFillColor(color);
    target.draw(arrow_head);

    // "î" / "ĵ" just beyond the tip.
    sf::Text label = makeLabel(basis_vector == BasisVector::I ? "î" : "ĵ", color, kVectorLabelSize);
    label.setStyle(sf::Text::Bold);
    placeLabel(label, Vec2d(tip), Vec2d(direction), transform.viewport().canvas());
    target.draw(label);
}

void PlotRenderer::drawHighlight(sf::RenderTarget& target, const CurvePoint& point) const {
    const float radius = to_pixels(kHighlightRadius);
    sf::CircleShape dot(radius);
    dot.setOrigin({radius, radius});
    dot.setPosition(point.screen);
    // A curve point in its curve's color; an intersection in the marker color.
    dot.setFillColor(point.color ? m_theme->adapt_curve_color(*point.color)
                                 : m_theme->intersection);
    dot.setOutlineColor(m_theme->intersectionFill);
    dot.setOutlineThickness(to_pixels(kHighlightOutline));
    target.draw(dot);
}

}  // namespace gc::plot
