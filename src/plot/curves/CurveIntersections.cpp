#include "plot/curves/CurveIntersections.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>

namespace gc::plot {
namespace {

/// Side of the cells of the spatial grid, in pixels.
constexpr double cell_pixels = 16.0;

/// Segments are searched this far around the canvas, in pixels.
constexpr double search_margin = 16.0;

/// A refined point may lie this far from the crossing of the polylines it
/// was found from, in pixels; farther, it belongs to another crossing.
constexpr double max_shift_pixels = 3.0;

/// Points closer than this on screen are the same point, in pixels.
constexpr double same_point_pixels = 0.75;

/// Root of E(p(s)) is accepted only where |E| has shrunk to this fraction
/// of its values at the ends of the bracket; otherwise it is a pole or a jump.
constexpr double pole_ratio = 1e-3;

constexpr int max_iterations = 100;

/// One segment of a curve: from pieces[piece][index] to pieces[piece][index + 1].
struct Segment {
    std::uint32_t piece;
    std::uint32_t index;
};

/// Buckets of segments by the screen cells their bounding boxes overlap.
class SpatialGrid {
public:
    explicit SpatialGrid(const sf::FloatRect& canvas) {
        m_origin = Vec2d(canvas.position) - Vec2d(search_margin, search_margin);
        const Vec2d size = Vec2d(canvas.size) + Vec2d(2.0 * search_margin, 2.0 * search_margin);
        m_columns = std::max(1, static_cast<int>(std::ceil(size.x / cell_pixels)));
        m_rows = std::max(1, static_cast<int>(std::ceil(size.y / cell_pixels)));
        m_cells.resize(static_cast<std::size_t>(m_columns) * static_cast<std::size_t>(m_rows));
    }

    /// Calls @p visit with the index of every cell the box [low, high] overlaps.
    template <typename Visit>
    void for_each_cell(Vec2d low, Vec2d high, Visit&& visit) const {
        const int first_column = std::max(0, to_cell_index(low.x - m_origin.x));
        const int first_row = std::max(0, to_cell_index(low.y - m_origin.y));
        const int last_column = std::min(m_columns - 1, to_cell_index(high.x - m_origin.x));
        const int last_row = std::min(m_rows - 1, to_cell_index(high.y - m_origin.y));
        for (int row = first_row; row <= last_row; ++row) {
            for (int column = first_column; column <= last_column; ++column) {
                visit(static_cast<std::size_t>(row) * static_cast<std::size_t>(m_columns) +
                      static_cast<std::size_t>(column));
            }
        }
    }

    void insert(std::uint32_t segment, Vec2d start, Vec2d end) {
        for_each_cell(min(start, end), max(start, end),
                      [&](std::size_t cell_index) { m_cells[cell_index].push_back(segment); });
    }

    [[nodiscard]] std::span<const std::uint32_t> segments_in(std::size_t cell_index) const {
        return m_cells[cell_index];
    }

    static Vec2d min(Vec2d first, Vec2d second) {
        return {std::min(first.x, second.x), std::min(first.y, second.y)};
    }
    static Vec2d max(Vec2d first, Vec2d second) {
        return {std::max(first.x, second.x), std::max(first.y, second.y)};
    }

private:
    static int to_cell_index(double offset) {
        // Clamped before the cast: far-away points would overflow an int.
        return static_cast<int>(std::floor(std::clamp(offset / cell_pixels, -1.0, 1e6)));
    }

    Vec2d m_origin;
    int m_columns = 1;
    int m_rows = 1;
    std::vector<std::vector<std::uint32_t>> m_cells;
};

/// Where two segments of the polylines cross.
struct Candidate {
    Segment first;   ///< the segment of the first curve
    Segment second;  ///< the segment of the second curve
    double position_on_first;  ///< 0 … 1 from the start of the first curve's segment
    double position_on_second;
    Vec2d screen;
};

/// The end of a segment: its start or its end point.
enum class SegmentEnd : std::uint32_t { Start = 0, End = 1 };

[[nodiscard]] std::vector<Candidate> find_candidates(const CurveShape& first,
                                                     const CurveShape& second,
                                                     const sf::FloatRect& canvas);
[[nodiscard]] std::optional<Vec2d> refine_candidate(const CurveShape& first,
                                                    const CurveShape& second,
                                                    const Candidate& candidate,
                                                    const PlotTransform& transform);
[[nodiscard]] std::vector<Segment> collect_segments(std::span<const ScreenPolyline> pieces);
[[nodiscard]] Vec2d locate_on_screen(const CurveShape& curve, Segment segment,
                                     SegmentEnd end = SegmentEnd::Start);
[[nodiscard]] double compute_cross_product(Vec2d first, Vec2d second);
[[nodiscard]] bool is_within_both_segments(double position_on_first, double position_on_second);
[[nodiscard]] std::optional<Vec2d> solve_along(const CurveShape& curve, Segment segment,
                                               double position_on_segment,
                                               const std::function<double(Vec2d)>& equation,
                                               const PlotTransform& transform);
[[nodiscard]] double compute_parameter(const CurveShape& curve, Segment segment, SegmentEnd end,
                                       const PlotTransform& transform);
[[nodiscard]] std::size_t point_index(Segment segment, SegmentEnd end);
bool have_same_sign(double first, double second);
bool is_bracket_exhausted(double low, double high);

/// A root of @p residual in [low, high] where it changes sign, by the
/// Illinois variant of false position; nothing without a sign change, or
/// across a pole.
template <typename Residual>
[[nodiscard]] std::optional<double> find_bracketed_root(const Residual& residual, double low,
                                                        double high) {
    double residual_at_low = residual(low);
    double residual_at_high = residual(high);
    if (!std::isfinite(residual_at_low) || !std::isfinite(residual_at_high)) return std::nullopt;
    if (residual_at_low == 0.0) return low;
    if (residual_at_high == 0.0) return high;
    if (have_same_sign(residual_at_low, residual_at_high)) return std::nullopt;
    const double scale = std::max(std::abs(residual_at_low), std::abs(residual_at_high));

    double root = low;
    int last_moved_side = 0;  // +1: high moved last time, −1: low moved
    for (int i = 0; i < max_iterations; ++i) {
        root = (low * residual_at_high - high * residual_at_low) /
               (residual_at_high - residual_at_low);
        if (!(root > std::min(low, high) && root < std::max(low, high))) root = 0.5 * (low + high);
        const double residual_at_root = residual(root);
        if (!std::isfinite(residual_at_root)) return std::nullopt;
        if (residual_at_root == 0.0) break;
        if (have_same_sign(residual_at_root, residual_at_high)) {
            high = root;
            residual_at_high = residual_at_root;
            if (last_moved_side == 1) residual_at_low *= 0.5;
            last_moved_side = 1;
        } else {
            low = root;
            residual_at_low = residual_at_root;
            if (last_moved_side == -1) residual_at_high *= 0.5;
            last_moved_side = -1;
        }
        if (is_bracket_exhausted(low, high)) break;
    }
    const bool is_pole = std::abs(residual(root)) > pole_ratio * scale;
    if (is_pole) return std::nullopt;
    return root;
}

/// Newton's method for R(x) = 0 in two unknowns, starting at @p guess,
/// with a Jacobian from central differences of steps @p step; converged
/// when a step is below @p tolerance in both unknowns.
template <typename Residual>
[[nodiscard]] std::optional<Vec2d> solve_by_newton(const Residual& residual, Vec2d guess,
                                                   Vec2d step, Vec2d tolerance) {
    const auto is_finite = [](Vec2d vector) {
        return std::isfinite(vector.x) && std::isfinite(vector.y);
    };
    for (int i = 0; i < max_iterations / 2; ++i) {
        const Vec2d residual_at_guess = residual(guess);
        if (!is_finite(residual_at_guess)) return std::nullopt;
        if (residual_at_guess.x == 0.0 && residual_at_guess.y == 0.0) return guess;
        // The columns of the Jacobian: ∂R/∂x₁ and ∂R/∂x₂.
        const Vec2d derivative_by_first =
            (residual(guess + Vec2d(step.x, 0.0)) - residual(guess - Vec2d(step.x, 0.0))) /
            (2.0 * step.x);
        const Vec2d derivative_by_second =
            (residual(guess + Vec2d(0.0, step.y)) - residual(guess - Vec2d(0.0, step.y))) /
            (2.0 * step.y);
        const double determinant = compute_cross_product(derivative_by_first, derivative_by_second);
        if (!std::isfinite(determinant) || determinant == 0.0) return std::nullopt;
        // Solve [∂R/∂x₁ ∂R/∂x₂]·δ = R by Cramer's rule.
        const Vec2d correction{
            compute_cross_product(residual_at_guess, derivative_by_second) / determinant,
            compute_cross_product(derivative_by_first, residual_at_guess) / determinant};
        guess -= correction;
        if (!is_finite(guess)) return std::nullopt;
        if (std::abs(correction.x) <= tolerance.x && std::abs(correction.y) <= tolerance.y)
            return guess;
    }
    return std::nullopt;
}

}  // namespace

std::vector<Vec2d> find_curve_intersections(const CurveShape& first, const CurveShape& second,
                                            const PlotTransform& transform, std::size_t limit) {
    std::vector<Vec2d> points;
    std::vector<Vec2d> screen_points;  ///< where each of points is on screen
    for (const Candidate& candidate :
         find_candidates(first, second, transform.viewport().canvas())) {
        if (points.size() >= limit) break;
        const std::optional<Vec2d> point = refine_candidate(first, second, candidate, transform);
        if (!point) continue;
        const Vec2d screen = transform.to_screen_exact(*point);
        if (!std::isfinite(screen.x) || !std::isfinite(screen.y)) continue;
        if ((screen - candidate.screen).length() > max_shift_pixels) continue;
        const bool is_duplicate = std::ranges::any_of(screen_points, [&](Vec2d other) {
            return (other - screen).length() < same_point_pixels;
        });
        if (is_duplicate) continue;
        points.push_back(*point);
        screen_points.push_back(screen);
    }
    return points;
}

CurveShape make_function_shape(std::span<const ScreenPolyline> pieces,
                               std::function<double(double)> function) {
    CurveShape shape;
    shape.pieces = pieces;
    shape.point = [function](double u) { return Vec2d{u, function(u)}; };
    shape.equation = [function = std::move(function)](Vec2d point) {
        return point.y - function(point.x);
    };
    return shape;
}

CurveShape make_parametric_shape(std::span<const ScreenPolyline> pieces,
                                 std::span<const std::vector<double>> parameters,
                                 std::function<Vec2d(double)> point) {
    CurveShape shape;
    shape.pieces = pieces;
    shape.parameters = parameters;
    shape.point = std::move(point);
    return shape;
}

CurveShape make_implicit_shape(std::span<const ScreenPolyline> pieces,
                               std::function<double(Vec2d)> function) {
    CurveShape shape;
    shape.pieces = pieces;
    shape.equation = std::move(function);
    return shape;
}

std::vector<ScreenPolyline> make_axis_pieces(int axis, const PlotTransform& transform) {
    const CoordinateRange range = transform.visible_range();
    // A margin of a whole span either side: the segment is clipped to the
    // canvas by the search anyway.
    const double low = axis == 0 ? range.u_min : range.v_min;
    const double high = axis == 0 ? range.u_max : range.v_max;
    const double span = high - low;
    const auto to_screen = [&](double coordinate) {
        return transform.to_screen(axis == 0 ? Vec2d{coordinate, 0.0} : Vec2d{0.0, coordinate});
    };
    return {ScreenPolyline{to_screen(low - span), to_screen(high + span)}};
}

CurveShape make_axis_shape(int axis, std::span<const ScreenPolyline> pieces) {
    CurveShape shape;
    shape.pieces = pieces;
    shape.parameter_axis = axis;
    if (axis == 0) {
        shape.point = [](double u) { return Vec2d{u, 0.0}; };
        shape.equation = [](Vec2d point) { return point.y; };
    } else {
        shape.point = [](double v) { return Vec2d{0.0, v}; };
        shape.equation = [](Vec2d point) { return point.x; };
    }
    return shape;
}

namespace {

/// Crossings of the polylines of @p first and @p second on screen.
[[nodiscard]] std::vector<Candidate> find_candidates(const CurveShape& first,
                                                     const CurveShape& second,
                                                     const sf::FloatRect& canvas) {
    const std::vector<Segment> segments_of_first = collect_segments(first.pieces);
    const std::vector<Segment> segments_of_second = collect_segments(second.pieces);
    if (segments_of_first.empty() || segments_of_second.empty()) return {};

    SpatialGrid grid(canvas);
    for (std::uint32_t segment_index = 0; segment_index < segments_of_second.size();
         ++segment_index) {
        grid.insert(segment_index, locate_on_screen(second, segments_of_second[segment_index]),
                    locate_on_screen(second, segments_of_second[segment_index], SegmentEnd::End));
    }

    // Segment pairs sharing several cells are met several times: collect
    // the pairs first, then test each once.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> pairs;
    for (std::uint32_t first_index = 0; first_index < segments_of_first.size(); ++first_index) {
        const Vec2d start = locate_on_screen(first, segments_of_first[first_index]);
        const Vec2d end = locate_on_screen(first, segments_of_first[first_index], SegmentEnd::End);
        grid.for_each_cell(SpatialGrid::min(start, end), SpatialGrid::max(start, end),
                           [&](std::size_t cell_index) {
                               for (const std::uint32_t second_index : grid.segments_in(cell_index))
                                   pairs.emplace_back(first_index, second_index);
                           });
    }
    std::ranges::sort(pairs);
    const auto [last, end] = std::ranges::unique(pairs);
    pairs.erase(last, end);

    std::vector<Candidate> candidates;
    for (const auto& [first_index, second_index] : pairs) {
        const Vec2d first_start = locate_on_screen(first, segments_of_first[first_index]);
        const Vec2d first_direction =
            locate_on_screen(first, segments_of_first[first_index], SegmentEnd::End) - first_start;
        const Vec2d second_start = locate_on_screen(second, segments_of_second[second_index]);
        const Vec2d second_direction =
            locate_on_screen(second, segments_of_second[second_index], SegmentEnd::End) -
            second_start;
        const double denominator = compute_cross_product(first_direction, second_direction);
        const bool are_parallel =
            std::abs(denominator) <= 1e-12 * first_direction.length() * second_direction.length();
        if (are_parallel) continue;
        const double position_on_first =
            compute_cross_product(second_start - first_start, second_direction) / denominator;
        const double position_on_second =
            compute_cross_product(second_start - first_start, first_direction) / denominator;
        if (!is_within_both_segments(position_on_first, position_on_second)) continue;
        candidates.push_back({segments_of_first[first_index], segments_of_second[second_index],
                              position_on_first, position_on_second,
                              first_start + position_on_first * first_direction});
    }
    return candidates;
}

/// The refined point of @p candidate, in basis coordinates.
[[nodiscard]] std::optional<Vec2d> refine_candidate(const CurveShape& first,
                                                    const CurveShape& second,
                                                    const Candidate& candidate,
                                                    const PlotTransform& transform) {
    // A parametrised curve against an equation: one unknown, bracketed.
    if (first.point && second.equation && (!first.equation || !second.point)) {
        return solve_along(first, candidate.first, candidate.position_on_first, second.equation,
                           transform);
    }
    if (second.point && first.equation) {
        return solve_along(second, candidate.second, candidate.position_on_second, first.equation,
                           transform);
    }

    if (first.equation && second.equation) {
        // Two implicit curves: E₁(u, v) = E₂(u, v) = 0.
        const sf::Vector2f screen(candidate.screen);
        const Vec2d start = transform.to_coordinates(screen);
        const Vec2d right = transform.to_coordinates(screen + sf::Vector2f(1.0f, 0.0f)) - start;
        const Vec2d down = transform.to_coordinates(screen + sf::Vector2f(0.0f, 1.0f)) - start;
        const double units_per_pixel =
            std::max({std::abs(right.x), std::abs(right.y), std::abs(down.x), std::abs(down.y)});
        return solve_by_newton(
            [&](Vec2d point) { return Vec2d{first.equation(point), second.equation(point)}; },
            start, Vec2d(1e-4 * units_per_pixel, 1e-4 * units_per_pixel),
            Vec2d(1e-9 * units_per_pixel, 1e-9 * units_per_pixel));
    }

    // Two parametric curves: p₁(s) = p₂(t).
    const double first_start =
        compute_parameter(first, candidate.first, SegmentEnd::Start, transform);
    const double first_end = compute_parameter(first, candidate.first, SegmentEnd::End, transform);
    const double second_start =
        compute_parameter(second, candidate.second, SegmentEnd::Start, transform);
    const double second_end =
        compute_parameter(second, candidate.second, SegmentEnd::End, transform);
    const double first_span = std::abs(first_end - first_start);
    const double second_span = std::abs(second_end - second_start);
    if (!(first_span > 0.0) || !(second_span > 0.0)) return std::nullopt;
    const Vec2d start{first_start + candidate.position_on_first * (first_end - first_start),
                      second_start + candidate.position_on_second * (second_end - second_start)};
    const auto solution = solve_by_newton(
        [&](Vec2d parameters) { return first.point(parameters.x) - second.point(parameters.y); },
        start, Vec2d(1e-4 * first_span, 1e-4 * second_span),
        Vec2d(1e-9 * first_span, 1e-9 * second_span));
    if (!solution) return std::nullopt;
    return first.point(solution->x);
}

[[nodiscard]] std::vector<Segment> collect_segments(std::span<const ScreenPolyline> pieces) {
    std::vector<Segment> segments;
    for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
        for (std::size_t index = 0; index + 1 < pieces[piece].size(); ++index) {
            segments.push_back(
                {static_cast<std::uint32_t>(piece), static_cast<std::uint32_t>(index)});
        }
    }
    return segments;
}

[[nodiscard]] Vec2d locate_on_screen(const CurveShape& curve, Segment segment, SegmentEnd end) {
    return Vec2d(curve.pieces[segment.piece][point_index(segment, end)]);
}

[[nodiscard]] double compute_cross_product(Vec2d first, Vec2d second) {
    return first.x * second.y - first.y * second.x;
}

/// True if the parameters along two segments, 0 … 1 each, both lie on
/// their segments, up to rounding.
[[nodiscard]] bool is_within_both_segments(double position_on_first, double position_on_second) {
    constexpr double slack = 1e-9;
    return !(position_on_first < -slack || position_on_first > 1.0 + slack ||
             position_on_second < -slack || position_on_second > 1.0 + slack);
}

/// Solves E(p(s)) = 0 near the crossing at @p position_on_segment (0 … 1) on segment
/// @p segment of the parametrised @p curve.
[[nodiscard]] std::optional<Vec2d> solve_along(const CurveShape& curve, Segment segment,
                                               double position_on_segment,
                                               const std::function<double(Vec2d)>& equation,
                                               const PlotTransform& transform) {
    const double start_parameter = compute_parameter(curve, segment, SegmentEnd::Start, transform);
    const double end_parameter = compute_parameter(curve, segment, SegmentEnd::End, transform);
    if (!std::isfinite(start_parameter) || !std::isfinite(end_parameter) ||
        start_parameter == end_parameter)
        return std::nullopt;
    const auto residual = [&](double parameter) { return equation(curve.point(parameter)); };

    // First a few pixels around the crossing: a long segment (an axis) may
    // hold several roots, and its ends show no sign change between two.
    const double segment_pixels =
        (locate_on_screen(curve, segment, SegmentEnd::End) - locate_on_screen(curve, segment))
            .length();
    const double crossing_parameter =
        start_parameter + position_on_segment * (end_parameter - start_parameter);
    std::optional<double> root;
    if (segment_pixels > 2.0 * max_shift_pixels) {
        const double max_shift =
            max_shift_pixels / segment_pixels * (end_parameter - start_parameter);
        root = find_bracketed_root(residual, crossing_parameter - max_shift,
                                   crossing_parameter + max_shift);
    }
    // Then the segment, then wider: the polyline's corners are rounded to
    // float, and the crossing may sit right on one.
    if (!root) root = find_bracketed_root(residual, start_parameter, end_parameter);
    if (!root) {
        const double margin = 0.5 * (end_parameter - start_parameter);
        root = find_bracketed_root(residual, start_parameter - margin, end_parameter + margin);
    }
    if (!root) return std::nullopt;
    return curve.point(*root);
}

/// The parameter s of @p curve at the @p end of @p segment.
[[nodiscard]] double compute_parameter(const CurveShape& curve, Segment segment, SegmentEnd end,
                                       const PlotTransform& transform) {
    if (!curve.parameters.empty())
        return curve.parameters[segment.piece][point_index(segment, end)];
    const Vec2d point =
        transform.to_coordinates(curve.pieces[segment.piece][point_index(segment, end)]);
    return curve.parameter_axis == 0 ? point.x : point.y;
}

[[nodiscard]] std::size_t point_index(Segment segment, SegmentEnd end) {
    return segment.index + static_cast<std::uint32_t>(end);
}

bool have_same_sign(double first, double second) {
    return (first > 0.0) == (second > 0.0);
}

/// True if [@p low, @p high] has shrunk to a few doubles.
bool is_bracket_exhausted(double low, double high) {
    return std::abs(high - low) <=
           4.0 * std::numeric_limits<double>::epsilon() * std::max(std::abs(low), std::abs(high));
}

}  // namespace

}  // namespace gc::plot
