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
constexpr double kCellPixels = 16.0;

/// Segments are searched this far around the canvas, in pixels.
constexpr double kSearchMargin = 16.0;

/// A refined point may lie this far from the crossing of the polylines it
/// was found from, in pixels; farther, it belongs to another crossing.
constexpr double kMaxShiftPixels = 3.0;

/// Points closer than this on screen are the same point, in pixels.
constexpr double kSamePointPixels = 0.75;

/// Root of E(p(s)) is accepted only where |E| has shrunk to this fraction
/// of its values at the ends of the bracket; otherwise it is a pole or a jump.
constexpr double kPoleRatio = 1e-3;

constexpr int kMaxIterations = 100;

[[nodiscard]] double computeCrossProduct(Vec2d a, Vec2d b) { return a.x * b.y - a.y * b.x; }

/// One segment of a curve: from pieces[piece][index] to pieces[piece][index + 1].
struct Segment {
    std::uint32_t piece;
    std::uint32_t index;
};

[[nodiscard]] std::vector<Segment> collectSegments(std::span<const ScreenPolyline> pieces) {
    std::vector<Segment> segments;
    for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
        for (std::size_t index = 0; index + 1 < pieces[piece].size(); ++index) {
            segments.push_back({static_cast<std::uint32_t>(piece), static_cast<std::uint32_t>(index)});
        }
    }
    return segments;
}

/// Buckets of segments by the screen cells their bounding boxes overlap.
class SpatialGrid {
public:
    explicit SpatialGrid(const sf::FloatRect& canvas) {
        m_origin = Vec2d(canvas.position) - Vec2d(kSearchMargin, kSearchMargin);
        const Vec2d size = Vec2d(canvas.size) + Vec2d(2.0 * kSearchMargin, 2.0 * kSearchMargin);
        m_columns = std::max(1, static_cast<int>(std::ceil(size.x / kCellPixels)));
        m_rows = std::max(1, static_cast<int>(std::ceil(size.y / kCellPixels)));
        m_cells.resize(static_cast<std::size_t>(m_columns) * static_cast<std::size_t>(m_rows));
    }

    /// Calls @p visit with the index of every cell the box [low, high] overlaps.
    template <typename Visit>
    void for_each_cell(Vec2d low, Vec2d high, Visit&& visit) const {
        const int firstColumn = std::max(0, to_cell_index(low.x - m_origin.x));
        const int firstRow = std::max(0, to_cell_index(low.y - m_origin.y));
        const int lastColumn = std::min(m_columns - 1, to_cell_index(high.x - m_origin.x));
        const int lastRow = std::min(m_rows - 1, to_cell_index(high.y - m_origin.y));
        for (int row = firstRow; row <= lastRow; ++row) {
            for (int column = firstColumn; column <= lastColumn; ++column) {
                visit(static_cast<std::size_t>(row) * static_cast<std::size_t>(m_columns) +
                      static_cast<std::size_t>(column));
            }
        }
    }

    void insert(std::uint32_t segment, Vec2d start, Vec2d end) {
        for_each_cell(min(start, end), max(start, end),
                      [&](std::size_t cellIndex) { m_cells[cellIndex].push_back(segment); });
    }

    [[nodiscard]] std::span<const std::uint32_t> segments_in(std::size_t cellIndex) const {
        return m_cells[cellIndex];
    }

    static Vec2d min(Vec2d a, Vec2d b) { return {std::min(a.x, b.x), std::min(a.y, b.y)}; }
    static Vec2d max(Vec2d a, Vec2d b) { return {std::max(a.x, b.x), std::max(a.y, b.y)}; }

private:
    static int to_cell_index(double offset) {
        // Clamped before the cast: far-away points would overflow an int.
        return static_cast<int>(std::floor(std::clamp(offset / kCellPixels, -1.0, 1e6)));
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

[[nodiscard]] std::size_t pointIndex(Segment segment, SegmentEnd end) {
    return segment.index + static_cast<std::uint32_t>(end);
}

[[nodiscard]] Vec2d locateOnScreen(const CurveShape& curve, Segment segment, SegmentEnd end = SegmentEnd::Start) {
    return Vec2d(curve.pieces[segment.piece][pointIndex(segment, end)]);
}

/// True if the parameters along two segments, 0 … 1 each, both lie on
/// their segments, up to rounding.
[[nodiscard]] bool isWithinBothSegments(double position_on_first, double position_on_second) {
    constexpr double kSlack = 1e-9;
    return !(position_on_first < -kSlack || position_on_first > 1.0 + kSlack ||
             position_on_second < -kSlack || position_on_second > 1.0 + kSlack);
}

/// Crossings of the polylines of @p first and @p second on screen.
[[nodiscard]] std::vector<Candidate> findCandidates(const CurveShape& first, const CurveShape& second,
                                                    const sf::FloatRect& canvas) {
    const std::vector<Segment> segmentsOfFirst = collectSegments(first.pieces);
    const std::vector<Segment> segmentsOfSecond = collectSegments(second.pieces);
    if (segmentsOfFirst.empty() || segmentsOfSecond.empty()) return {};

    SpatialGrid grid(canvas);
    for (std::uint32_t segment_index = 0; segment_index < segmentsOfSecond.size();
         ++segment_index) {
        grid.insert(segment_index, locateOnScreen(second, segmentsOfSecond[segment_index]),
                    locateOnScreen(second, segmentsOfSecond[segment_index], SegmentEnd::End));
    }

    // Segment pairs sharing several cells are met several times: collect
    // the pairs first, then test each once.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> pairs;
    for (std::uint32_t first_index = 0; first_index < segmentsOfFirst.size(); ++first_index) {
        const Vec2d start = locateOnScreen(first, segmentsOfFirst[first_index]);
        const Vec2d end = locateOnScreen(first, segmentsOfFirst[first_index], SegmentEnd::End);
        grid.for_each_cell(SpatialGrid::min(start, end), SpatialGrid::max(start, end),
                           [&](std::size_t cellIndex) {
                               for (const std::uint32_t second_index : grid.segments_in(cellIndex))
                                   pairs.emplace_back(first_index, second_index);
                           });
    }
    std::ranges::sort(pairs);
    const auto [last, end] = std::ranges::unique(pairs);
    pairs.erase(last, end);

    std::vector<Candidate> candidates;
    for (const auto& [first_index, second_index] : pairs) {
        const Vec2d firstStart = locateOnScreen(first, segmentsOfFirst[first_index]);
        const Vec2d firstDirection =
            locateOnScreen(first, segmentsOfFirst[first_index], SegmentEnd::End) - firstStart;
        const Vec2d secondStart = locateOnScreen(second, segmentsOfSecond[second_index]);
        const Vec2d secondDirection =
            locateOnScreen(second, segmentsOfSecond[second_index], SegmentEnd::End) - secondStart;
        const double denominator = computeCrossProduct(firstDirection, secondDirection);
        const bool are_parallel =
            std::abs(denominator) <= 1e-12 * firstDirection.length() * secondDirection.length();
        if (are_parallel) continue;
        const double position_on_first =
            computeCrossProduct(secondStart - firstStart, secondDirection) / denominator;
        const double position_on_second =
            computeCrossProduct(secondStart - firstStart, firstDirection) / denominator;
        if (!isWithinBothSegments(position_on_first, position_on_second)) continue;
        candidates.push_back({segmentsOfFirst[first_index], segmentsOfSecond[second_index],
                              position_on_first, position_on_second,
                              firstStart + position_on_first * firstDirection});
    }
    return candidates;
}

/// The parameter s of @p curve at the @p end of @p segment.
[[nodiscard]] double computeParameter(const CurveShape& curve, Segment segment, SegmentEnd end,
                                      const PlotTransform& transform) {
    if (!curve.parameters.empty()) return curve.parameters[segment.piece][pointIndex(segment, end)];
    const Vec2d point = transform.toCoordinates(curve.pieces[segment.piece][pointIndex(segment, end)]);
    return curve.parameterAxis == 0 ? point.x : point.y;
}

bool haveSameSign(double first, double second) { return (first > 0.0) == (second > 0.0); }

/// True if [@p low, @p high] has shrunk to a few doubles.
bool isBracketExhausted(double low, double high) {
    return std::abs(high - low) <= 4.0 * std::numeric_limits<double>::epsilon() * std::max(std::abs(low), std::abs(high));
}

/// A root of @p residual in [low, high] where it changes sign, by the
/// Illinois variant of false position; nothing without a sign change, or
/// across a pole.
template <typename Residual>
[[nodiscard]] std::optional<double> findBracketedRoot(const Residual& residual, double low, double high) {
    double residualAtLow = residual(low);
    double residualAtHigh = residual(high);
    if (!std::isfinite(residualAtLow) || !std::isfinite(residualAtHigh)) return std::nullopt;
    if (residualAtLow == 0.0) return low;
    if (residualAtHigh == 0.0) return high;
    if (haveSameSign(residualAtLow, residualAtHigh)) return std::nullopt;
    const double scale = std::max(std::abs(residualAtLow), std::abs(residualAtHigh));

    double root = low;
    int last_moved_side = 0;  // +1: high moved last time, −1: low moved
    for (int i = 0; i < kMaxIterations; ++i) {
        root = (low * residualAtHigh - high * residualAtLow) / (residualAtHigh - residualAtLow);
        if (!(root > std::min(low, high) && root < std::max(low, high))) root = 0.5 * (low + high);
        const double residual_at_root = residual(root);
        if (!std::isfinite(residual_at_root)) return std::nullopt;
        if (residual_at_root == 0.0) break;
        if (haveSameSign(residual_at_root, residualAtHigh)) {
            high = root;
            residualAtHigh = residual_at_root;
            if (last_moved_side == 1) residualAtLow *= 0.5;
            last_moved_side = 1;
        } else {
            low = root;
            residualAtLow = residual_at_root;
            if (last_moved_side == -1) residualAtHigh *= 0.5;
            last_moved_side = -1;
        }
        if (isBracketExhausted(low, high)) break;
    }
    const bool isPole = std::abs(residual(root)) > kPoleRatio * scale;
    if (isPole) return std::nullopt;
    return root;
}

/// Solves E(p(s)) = 0 near the crossing at @p position_on_segment (0 … 1) on segment
/// @p segment of the parametrised @p curve.
[[nodiscard]] std::optional<Vec2d> solveAlong(const CurveShape& curve, Segment segment,
                                              double position_on_segment,
                                              const std::function<double(Vec2d)>& equation,
                                              const PlotTransform& transform) {
    const double start_parameter = computeParameter(curve, segment, SegmentEnd::Start, transform);
    const double end_parameter = computeParameter(curve, segment, SegmentEnd::End, transform);
    if (!std::isfinite(start_parameter) || !std::isfinite(end_parameter) ||
        start_parameter == end_parameter)
        return std::nullopt;
    const auto residual = [&](double parameter) { return equation(curve.point(parameter)); };

    // First a few pixels around the crossing: a long segment (an axis) may
    // hold several roots, and its ends show no sign change between two.
    const double segmentPixels =
        (locateOnScreen(curve, segment, SegmentEnd::End) - locateOnScreen(curve, segment)).length();
    const double crossing_parameter =
        start_parameter + position_on_segment * (end_parameter - start_parameter);
    std::optional<double> root;
    if (segmentPixels > 2.0 * kMaxShiftPixels) {
        const double max_shift =
            kMaxShiftPixels / segmentPixels * (end_parameter - start_parameter);
        root = findBracketedRoot(residual, crossing_parameter - max_shift,
                                 crossing_parameter + max_shift);
    }
    // Then the segment, then wider: the polyline's corners are rounded to
    // float, and the crossing may sit right on one.
    if (!root) root = findBracketedRoot(residual, start_parameter, end_parameter);
    if (!root) {
        const double margin = 0.5 * (end_parameter - start_parameter);
        root = findBracketedRoot(residual, start_parameter - margin, end_parameter + margin);
    }
    if (!root) return std::nullopt;
    return curve.point(*root);
}

/// Newton's method for R(x) = 0 in two unknowns, starting at @p guess,
/// with a Jacobian from central differences of steps @p step; converged
/// when a step is below @p tolerance in both unknowns.
template <typename Residual>
[[nodiscard]] std::optional<Vec2d> solveByNewton(const Residual& residual, Vec2d guess, Vec2d step, Vec2d tolerance) {
    const auto isFinite = [](Vec2d vector) {
        return std::isfinite(vector.x) && std::isfinite(vector.y);
    };
    for (int i = 0; i < kMaxIterations / 2; ++i) {
        const Vec2d residualAtGuess = residual(guess);
        if (!isFinite(residualAtGuess)) return std::nullopt;
        if (residualAtGuess.x == 0.0 && residualAtGuess.y == 0.0) return guess;
        // The columns of the Jacobian: ∂R/∂x₁ and ∂R/∂x₂.
        const Vec2d derivativeByFirst =
            (residual(guess + Vec2d(step.x, 0.0)) - residual(guess - Vec2d(step.x, 0.0))) / (2.0 * step.x);
        const Vec2d derivativeBySecond =
            (residual(guess + Vec2d(0.0, step.y)) - residual(guess - Vec2d(0.0, step.y))) / (2.0 * step.y);
        const double determinant = computeCrossProduct(derivativeByFirst, derivativeBySecond);
        if (!std::isfinite(determinant) || determinant == 0.0) return std::nullopt;
        // Solve [∂R/∂x₁ ∂R/∂x₂]·δ = R by Cramer's rule.
        const Vec2d correction{
            computeCrossProduct(residualAtGuess, derivativeBySecond) / determinant,
            computeCrossProduct(derivativeByFirst, residualAtGuess) / determinant};
        guess -= correction;
        if (!isFinite(guess)) return std::nullopt;
        if (std::abs(correction.x) <= tolerance.x && std::abs(correction.y) <= tolerance.y)
            return guess;
    }
    return std::nullopt;
}

/// The refined point of @p candidate, in basis coordinates.
[[nodiscard]] std::optional<Vec2d> refine_candidate(const CurveShape& first,
                                                    const CurveShape& second,
                                                    const Candidate& candidate,
                                                    const PlotTransform& transform) {
    // A parametrised curve against an equation: one unknown, bracketed.
    if (first.point && second.equation && (!first.equation || !second.point)) {
        return solveAlong(first, candidate.first, candidate.position_on_first, second.equation,
                          transform);
    }
    if (second.point && first.equation) {
        return solveAlong(second, candidate.second, candidate.position_on_second, first.equation,
                          transform);
    }

    if (first.equation && second.equation) {
        // Two implicit curves: E₁(u, v) = E₂(u, v) = 0.
        const sf::Vector2f screen(candidate.screen);
        const Vec2d start = transform.toCoordinates(screen);
        const Vec2d right = transform.toCoordinates(screen + sf::Vector2f(1.0f, 0.0f)) - start;
        const Vec2d down = transform.toCoordinates(screen + sf::Vector2f(0.0f, 1.0f)) - start;
        const double unitsPerPixel =
            std::max({std::abs(right.x), std::abs(right.y), std::abs(down.x), std::abs(down.y)});
        return solveByNewton([&](Vec2d point) { return Vec2d{first.equation(point), second.equation(point)}; },
                             start, Vec2d(1e-4 * unitsPerPixel, 1e-4 * unitsPerPixel),
                             Vec2d(1e-9 * unitsPerPixel, 1e-9 * unitsPerPixel));
    }

    // Two parametric curves: p₁(s) = p₂(t).
    const double first_start =
        computeParameter(first, candidate.first, SegmentEnd::Start, transform);
    const double first_end = computeParameter(first, candidate.first, SegmentEnd::End, transform);
    const double second_start =
        computeParameter(second, candidate.second, SegmentEnd::Start, transform);
    const double second_end =
        computeParameter(second, candidate.second, SegmentEnd::End, transform);
    const double first_span = std::abs(first_end - first_start);
    const double second_span = std::abs(second_end - second_start);
    if (!(first_span > 0.0) || !(second_span > 0.0)) return std::nullopt;
    const Vec2d start{first_start + candidate.position_on_first * (first_end - first_start),
                      second_start + candidate.position_on_second * (second_end - second_start)};
    const auto solution = solveByNewton(
        [&](Vec2d parameters) { return first.point(parameters.x) - second.point(parameters.y); },
        start, Vec2d(1e-4 * first_span, 1e-4 * second_span),
        Vec2d(1e-9 * first_span, 1e-9 * second_span));
    if (!solution) return std::nullopt;
    return first.point(solution->x);
}

}  // namespace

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
    const CoordinateRange range = transform.visibleRange();
    // A margin of a whole span either side: the segment is clipped to the
    // canvas by the search anyway.
    const double low = axis == 0 ? range.uMin : range.vMin;
    const double high = axis == 0 ? range.uMax : range.vMax;
    const double span = high - low;
    const auto toScreen = [&](double coordinate) {
        return transform.toScreen(axis == 0 ? Vec2d{coordinate, 0.0} : Vec2d{0.0, coordinate});
    };
    return {ScreenPolyline{toScreen(low - span), toScreen(high + span)}};
}

CurveShape make_axis_shape(int axis, std::span<const ScreenPolyline> pieces) {
    CurveShape shape;
    shape.pieces = pieces;
    shape.parameterAxis = axis;
    if (axis == 0) {
        shape.point = [](double u) { return Vec2d{u, 0.0}; };
        shape.equation = [](Vec2d point) { return point.y; };
    } else {
        shape.point = [](double v) { return Vec2d{0.0, v}; };
        shape.equation = [](Vec2d point) { return point.x; };
    }
    return shape;
}

std::vector<Vec2d> findCurveIntersections(const CurveShape& first, const CurveShape& second,
                                          const PlotTransform& transform, std::size_t limit) {
    std::vector<Vec2d> points;
    std::vector<Vec2d> screen_points;  ///< where each of points is on screen
    for (const Candidate& candidate :
         findCandidates(first, second, transform.viewport().canvas())) {
        if (points.size() >= limit) break;
        const std::optional<Vec2d> point = refine_candidate(first, second, candidate, transform);
        if (!point) continue;
        const Vec2d screen = transform.toScreenExact(*point);
        if (!std::isfinite(screen.x) || !std::isfinite(screen.y)) continue;
        if ((screen - candidate.screen).length() > kMaxShiftPixels) continue;
        const bool is_duplicate = std::ranges::any_of(screen_points, [&](Vec2d other) {
            return (other - screen).length() < kSamePointPixels;
        });
        if (is_duplicate) continue;
        points.push_back(*point);
        screen_points.push_back(screen);
    }
    return points;
}

}  // namespace gc::plot
