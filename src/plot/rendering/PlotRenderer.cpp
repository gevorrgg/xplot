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
constexpr float curve_width = 3.0f;
constexpr float axis_width = 1.5f;
constexpr float label_size = 13.0f;
constexpr float label_halo_width = 3.0f;
constexpr float label_gap = 6.0f;
constexpr float label_margin = 4.0f;
constexpr float min_major_grid_spacing = 90.0f;
constexpr float highlight_radius = 5.5f;
constexpr float highlight_outline = 2.5f;
constexpr float intersection_radius = 4.0f;
constexpr float intersection_ring = 2.0f;
constexpr float vector_width = 3.0f;
constexpr float vector_head_length = 15.0f;
constexpr float vector_label_size = 17.0f;
constexpr float handle_radius = 13.0f;

/// Guards against drawing millions of lines if something goes wrong.
constexpr long long max_lines_per_family = 2000;

/// Integer multiples k of @p step with k·step inside [from, to].
struct MultipleRange {
    long long first;
    long long last;
};

/// A grid line on screen: the point where it crosses the other axis and
/// the screen step for one unit along it.
struct ScreenLine {
    Vec2d point;
    Vec2d direction;
};

MultipleRange find_multiples_within(double from, double to, double step);
ScreenLine make_grid_line(const PlotTransform& transform, bool is_constant_u, double coordinate);
double snap_to_pixel_center(double coordinate);
sf::FloatRect shrink_rect(const sf::FloatRect& rect, float margin);
Vec2d normalize(Vec2d vector);

}  // namespace

PlotRenderer::PlotRenderer(const std::filesystem::path& label_font) : m_font(label_font) {}

void PlotRenderer::draw(sf::RenderTarget& target, const PlotTransform& transform,
                        const GraphList& graphs, const Scene& scene,
                        const std::optional<CurvePoint>& highlight, const BasisOverlay& overlay) const {
    // Each family of lines gets its own step, chosen from the real distance
    // between neighbouring lines on screen. For a skewed or stretched basis
    // the two differ, and neither equals the length of î or ĵ.
    const GridSpacing u_spacing = plot::choose_grid_spacing(transform.pixels_between_u_lines(),
                                                            to_pixels(min_major_grid_spacing));
    const GridSpacing v_spacing = plot::choose_grid_spacing(transform.pixels_between_v_lines(),
                                                            to_pixels(min_major_grid_spacing));

    draw_grid_lines(target, transform, Axis::U, u_spacing.minor, m_theme->minor_grid);
    draw_grid_lines(target, transform, Axis::V, v_spacing.minor, m_theme->minor_grid);
    draw_grid_lines(target, transform, Axis::U, u_spacing.major, m_theme->major_grid);
    draw_grid_lines(target, transform, Axis::V, v_spacing.major, m_theme->major_grid);
    draw_axes(target, transform);
    draw_tick_labels(target, transform, Axis::U, u_spacing.major, scene);
    draw_tick_labels(target, transform, Axis::V, v_spacing.major, scene);
    draw_origin_label(target, transform, scene);
    draw_curves(target, graphs, scene);
    draw_intersections(target, scene);

    if (overlay.are_vectors_visible) {
        for (const BasisVector basis_vector : {BasisVector::I, BasisVector::J}) {
            draw_basis_vector(target, transform, basis_vector,
                              overlay.active_vector == basis_vector);
        }
    }
    if (highlight) draw_highlight(target, *highlight);
}

void PlotRenderer::draw_grid_lines(sf::RenderTarget& target, const PlotTransform& transform,
                                   Axis axis, double step, sf::Color color) const {
    const sf::FloatRect& canvas = transform.viewport().canvas();
    const CoordinateRange range = transform.visible_range();
    const bool is_constant_u = axis == Axis::U;
    const auto [first, last] = is_constant_u
                                   ? find_multiples_within(range.u_min, range.u_max, step)
                                   : find_multiples_within(range.v_min, range.v_max, step);

    sf::VertexArray lines(sf::PrimitiveType::Lines);
    for (long long multiple = first; multiple <= last; ++multiple) {
        ScreenLine line =
            make_grid_line(transform, is_constant_u, static_cast<double>(multiple) * step);

        // Axis-parallel lines are snapped to pixel centres to stay crisp.
        if (line.direction.x == 0.0) line.point.x = snap_to_pixel_center(line.point.x);
        if (line.direction.y == 0.0) line.point.y = snap_to_pixel_center(line.point.y);

        const auto visible_part = plot::clip_line(line.point, line.direction, canvas);
        if (!visible_part) continue;
        lines.append({sf::Vector2f(line.point + line.direction * visible_part->from), color});
        lines.append({sf::Vector2f(line.point + line.direction * visible_part->to), color});
    }
    target.draw(lines);
}

void PlotRenderer::draw_axes(sf::RenderTarget& target, const PlotTransform& transform) const {
    const sf::FloatRect& canvas = transform.viewport().canvas();
    const Vec2d origin = transform.to_screen_exact({0.0, 0.0});

    sf::VertexArray triangles(sf::PrimitiveType::Triangles);
    for (const Vec2d direction :
         {transform.screen_delta({1.0, 0.0}), transform.screen_delta({0.0, 1.0})}) {
        const auto visible_part = plot::clip_line(origin, direction, canvas);
        if (!visible_part) continue;
        const std::array ends{sf::Vector2f(origin + direction * visible_part->from),
                              sf::Vector2f(origin + direction * visible_part->to)};
        plot::append_thick_polyline(triangles, ends, to_pixels(axis_width), m_theme->axis);
    }
    target.draw(triangles);
}

void PlotRenderer::draw_tick_labels(sf::RenderTarget& target, const PlotTransform& transform,
                                    Axis axis, double step, const Scene& scene) const {
    // Labels stay in the focus: when an axis scrolls away they slide to the
    // edge the user can see, not under a floating sidebar.
    const sf::FloatRect& visible_area = transform.viewport().focus();
    const sf::FloatRect label_area = shrink_rect(visible_area, to_pixels(label_margin));
    const CoordinateRange range = transform.visible_range();
    const bool is_constant_u = axis == Axis::U;
    const auto [first, last] = is_constant_u
                                   ? find_multiples_within(range.u_min, range.u_max, step)
                                   : find_multiples_within(range.v_min, range.v_max, step);

    // Labels of the u axis sit on its −v side ("below"), those of the v axis
    // on its −u side ("left"): with the standard basis, the usual places
    // under the x axis and left of the y axis.
    const Vec2d away_direction = normalize(is_constant_u ? -transform.screen_delta({0.0, 1.0})
                                                         : -transform.screen_delta({1.0, 0.0}));

    // The axis these labels number: v = 0 for the u labels, u = 0 for the v ones.
    const ScreenLine axis_line = make_grid_line(transform, !is_constant_u, 0.0);
    const bool is_axis_visible =
        plot::clip_line(axis_line.point, axis_line.direction, label_area).has_value();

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
        const auto visible_part = plot::clip_line(line.point, line.direction, label_area);
        if (!visible_part) continue;
        const bool is_crossing_visible = visible_part->from <= 0.0 && 0.0 <= visible_part->to;
        if (is_axis_visible && !is_crossing_visible) continue;
        const double label_position = std::clamp(0.0, visible_part->from, visible_part->to);

        sf::Text label =
            make_label(plot::format_tick_label(coordinate, step), m_theme->label, label_size);
        place_label_clear_of_markers(label, line.point + line.direction * label_position,
                                     away_direction, visible_area, scene);
        target.draw(label);
    }
}

void PlotRenderer::draw_origin_label(sf::RenderTarget& target, const PlotTransform& transform,
                                     const Scene& scene) const {
    const sf::FloatRect area = shrink_rect(transform.viewport().focus(), to_pixels(label_margin));
    Vec2d origin = transform.to_screen_exact({0.0, 0.0});
    origin.x = std::clamp<double>(origin.x, area.position.x, area.position.x + area.size.x);
    origin.y = std::clamp<double>(origin.y, area.position.y, area.position.y + area.size.y);

    // Between the −u and −v half-axes: the lower left corner, normally.
    const Vec2d away_direction = normalize(normalize(-transform.screen_delta({1.0, 0.0})) +
                                           normalize(-transform.screen_delta({0.0, 1.0})));

    sf::Text label = make_label("0", m_theme->label, label_size);
    place_label_clear_of_markers(label, origin, away_direction, transform.viewport().focus(),
                                 scene);
    target.draw(label);
}

void PlotRenderer::draw_curves(sf::RenderTarget& target, const GraphList& graphs,
                               const Scene& scene) const {
    // In list order, so later graphs are drawn on top of earlier ones.
    for (const Graph& graph : graphs) {
        const SampledCurve* curve = scene.find_curve(graph.id());
        if (curve == nullptr) continue;

        sf::VertexArray triangles(sf::PrimitiveType::Triangles);
        for (const ScreenPolyline& piece : curve->pieces) {
            plot::append_thick_polyline(triangles, piece, to_pixels(curve_width),
                                        m_theme->adapt_curve_color(graph.color()));
        }
        target.draw(triangles);
    }
}

void PlotRenderer::draw_intersections(sf::RenderTarget& target, const Scene& scene) const {
    // Hollow rings: they mark the point without hiding the curves' colors.
    const float radius = to_pixels(intersection_radius);
    sf::CircleShape marker(radius, 24);
    marker.setOrigin({radius, radius});
    marker.setFillColor(m_theme->intersection_fill);
    marker.setOutlineThickness(to_pixels(intersection_ring));
    for (const Intersection& point : scene.intersections()) {
        marker.setOutlineColor(point.ring ? m_theme->adapt_curve_color(*point.ring)
                                          : m_theme->intersection);
        marker.setPosition(point.screen);
        target.draw(marker);
    }
}

void PlotRenderer::draw_basis_vector(sf::RenderTarget& target, const PlotTransform& transform,
                                     BasisVector basis_vector, bool is_active) const {
    const sf::Color color = basis_vector == BasisVector::I ? m_theme->basis_i : m_theme->basis_j;
    const sf::Vector2f origin = transform.to_screen({0.0, 0.0});
    const sf::Vector2f tip = plot::locate_basis_vector_tip(transform, basis_vector);
    const sf::Vector2f arrow = tip - origin;
    const float length = arrow.length();
    if (length < 1.0f) return;

    const sf::Vector2f direction = arrow / length;
    const sf::Vector2f normal{-direction.y, direction.x};

    if (is_active) {
        const float radius = to_pixels(handle_radius);
        sf::CircleShape handle(radius);
        handle.setOrigin({radius, radius});
        handle.setPosition(tip);
        handle.setFillColor(sf::Color(color.r, color.g, color.b, 45));
        handle.setOutlineColor(sf::Color(color.r, color.g, color.b, 150));
        handle.setOutlineThickness(to_pixels(1.5f));
        target.draw(handle);
    }

    // Shaft and head; the head shrinks for very short vectors.
    const float head_length = std::min(to_pixels(vector_head_length), 0.45f * length);
    const float head_half_width = 0.42f * head_length;
    const sf::Vector2f head_base = tip - direction * head_length;

    sf::VertexArray arrow_shaft(sf::PrimitiveType::Triangles);
    const std::array points{origin, head_base + direction * (0.2f * head_length)};
    plot::append_thick_polyline(arrow_shaft, points, to_pixels(vector_width), color);
    target.draw(arrow_shaft);

    sf::ConvexShape arrow_head(3);
    arrow_head.setPoint(0, tip);
    arrow_head.setPoint(1, head_base + normal * head_half_width);
    arrow_head.setPoint(2, head_base - normal * head_half_width);
    arrow_head.setFillColor(color);
    target.draw(arrow_head);

    // "î" / "ĵ" just beyond the tip.
    sf::Text label =
        make_label(basis_vector == BasisVector::I ? "î" : "ĵ", color, vector_label_size);
    label.setStyle(sf::Text::Bold);
    place_label(label, Vec2d(tip), Vec2d(direction), transform.viewport().canvas());
    target.draw(label);
}

void PlotRenderer::draw_highlight(sf::RenderTarget& target, const CurvePoint& point) const {
    const float radius = to_pixels(highlight_radius);
    sf::CircleShape dot(radius);
    dot.setOrigin({radius, radius});
    dot.setPosition(point.screen);
    // A curve point in its curve's color; an intersection in the marker color.
    dot.setFillColor(point.color ? m_theme->adapt_curve_color(*point.color)
                                 : m_theme->intersection);
    dot.setOutlineColor(m_theme->intersection_fill);
    dot.setOutlineThickness(to_pixels(highlight_outline));
    target.draw(dot);
}

sf::Text PlotRenderer::make_label(const std::string& utf8, sf::Color color, float size) const {
    // Glyphs are rasterised at the physical size, so labels stay sharp on
    // high-resolution screens.
    sf::Text text(m_font, sf::String::fromUtf8(utf8.begin(), utf8.end()),
                  static_cast<unsigned>(std::lround(to_pixels(size))));
    text.setFillColor(color);
    text.setOutlineColor(m_theme->label_halo);
    text.setOutlineThickness(to_pixels(label_halo_width));
    return text;
}

void PlotRenderer::place_label_clear_of_markers(sf::Text& label, Vec2d anchor, Vec2d away_direction,
                                                const sf::FloatRect& canvas,
                                                const Scene& scene) const {
    place_label(label, anchor, away_direction, canvas);
    if (!is_covered_by_marker(label, scene)) return;
    const sf::Vector2f first = label.getPosition();
    place_label(label, anchor, -away_direction, canvas);
    if (is_covered_by_marker(label, scene))
        label.setPosition(first);  // covered either way: keep the usual side
}

void PlotRenderer::place_label(sf::Text& label, Vec2d anchor, Vec2d away_direction,
                               const sf::FloatRect& canvas) const {
    const sf::FloatRect label_bounds = label.getLocalBounds();
    const Vec2d half_size{label_bounds.size.x / 2.0, label_bounds.size.y / 2.0};

    // Distance from the centre of the box to its edge in direction `away_direction`
    // (the support function of a rectangle), so the gap is the same
    // whichever way the label is pushed.
    const double label_extent =
        half_size.x * std::abs(away_direction.x) + half_size.y * std::abs(away_direction.y);
    Vec2d center = anchor + away_direction * (to_pixels(label_gap) + label_extent);

    const sf::FloatRect area = shrink_rect(canvas, to_pixels(label_margin));
    center.x = std::clamp(center.x, area.position.x + half_size.x,
                          area.position.x + area.size.x - half_size.x);
    center.y = std::clamp(center.y, area.position.y + half_size.y,
                          area.position.y + area.size.y - half_size.y);

    label.setPosition(sf::Vector2f(center - half_size) - label_bounds.position);
}

bool PlotRenderer::is_covered_by_marker(const sf::Text& label, const Scene& scene) const {
    // The label's box with its halo, against the marker's ring.
    const sf::FloatRect label_bounds =
        shrink_rect(label.getGlobalBounds(), -to_pixels(label_halo_width));
    const float marker_radius = to_pixels(intersection_radius + intersection_ring);
    return std::ranges::any_of(scene.intersections(), [&](const Intersection& point) {
        const sf::Vector2f nearest{std::clamp(point.screen.x, label_bounds.position.x,
                                              label_bounds.position.x + label_bounds.size.x),
                                   std::clamp(point.screen.y, label_bounds.position.y,
                                              label_bounds.position.y + label_bounds.size.y)};
        return (point.screen - nearest).length() < marker_radius;
    });
}

namespace {

MultipleRange find_multiples_within(double from, double to, double step) {
    const auto first = static_cast<long long>(std::ceil(from / step));
    const auto last = static_cast<long long>(std::floor(to / step));
    return {first, std::min(last, first + max_lines_per_family)};
}

/// The line u = coordinate (@p is_constant_u) or v = coordinate.
///
/// u = coordinate is the set { (coordinate, t) : t ∈ ℝ }: it crosses the u axis at
/// (coordinate, 0) and runs along ĵ. Likewise v = coordinate runs along î.
ScreenLine make_grid_line(const PlotTransform& transform, bool is_constant_u, double coordinate) {
    if (is_constant_u)
        return {transform.to_screen_exact({coordinate, 0.0}), transform.screen_delta({0.0, 1.0})};
    return {transform.to_screen_exact({0.0, coordinate}), transform.screen_delta({1.0, 0.0})};
}

/// Centre of the pixel containing @p coordinate: crisp 1-pixel lines.
double snap_to_pixel_center(double coordinate) {
    return std::floor(coordinate) + 0.5;
}

sf::FloatRect shrink_rect(const sf::FloatRect& rect, float margin) {
    return {rect.position + sf::Vector2f(margin, margin),
            rect.size - sf::Vector2f(2.0f * margin, 2.0f * margin)};
}

Vec2d normalize(Vec2d vector) {
    const double length = vector.length();
    return length > 0.0 ? vector / length : Vec2d{};
}

}  // namespace

}  // namespace gc::plot
