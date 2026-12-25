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
    void forCells(Vec2d low, Vec2d high, Visit&& visit) const {
        const int firstColumn = std::max(0, cell(low.x - m_origin.x));
        const int firstRow = std::max(0, cell(low.y - m_origin.y));
        const int lastColumn = std::min(m_columns - 1, cell(high.x - m_origin.x));
        const int lastRow = std::min(m_rows - 1, cell(high.y - m_origin.y));
        for (int row = firstRow; row <= lastRow; ++row) {
            for (int column = firstColumn; column <= lastColumn; ++column) {
                visit(static_cast<std::size_t>(row) * static_cast<std::size_t>(m_columns) +
                      static_cast<std::size_t>(column));
            }
        }
    }

    void insert(std::uint32_t segment, Vec2d start, Vec2d end) {
        forCells(min(start, end), max(start, end), [&](std::size_t cellIndex) { m_cells[cellIndex].push_back(segment); });
    }

    [[nodiscard]] std::span<const std::uint32_t> at(std::size_t cellIndex) const { return m_cells[cellIndex]; }

    static Vec2d min(Vec2d a, Vec2d b) { return {std::min(a.x, b.x), std::min(a.y, b.y)}; }
    static Vec2d max(Vec2d a, Vec2d b) { return {std::max(a.x, b.x), std::max(a.y, b.y)}; }

private:
    static int cell(double offset) {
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
    double alongFirst;  ///< 0 … 1 from the start of the first curve's segment
    double alongSecond;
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
[[nodiscard]] bool isWithinBothSegments(double alongFirst, double alongSecond) {
    constexpr double kSlack = 1e-9;
    return !(alongFirst < -kSlack || alongFirst > 1.0 + kSlack || alongSecond < -kSlack ||
             alongSecond > 1.0 + kSlack);
}

/// Crossings of the polylines of @p first and @p second on screen.
[[nodiscard]] std::vector<Candidate> findCandidates(const CurveShape& first, const CurveShape& second,
                                                    const sf::FloatRect& canvas) {
    const std::vector<Segment> segmentsOfFirst = collectSegments(first.pieces);
    const std::vector<Segment> segmentsOfSecond = collectSegments(second.pieces);
    if (segmentsOfFirst.empty() || segmentsOfSecond.empty()) return {};

    SpatialGrid grid(canvas);
    for (std::uint32_t j = 0; j < segmentsOfSecond.size(); ++j) {
        grid.insert(j, locateOnScreen(second, segmentsOfSecond[j]),
                    locateOnScreen(second, segmentsOfSecond[j], SegmentEnd::End));
    }

    // Segment pairs sharing several cells are met several times: collect
    // the pairs first, then test each once.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> pairs;
    for (std::uint32_t i = 0; i < segmentsOfFirst.size(); ++i) {
        const Vec2d start = locateOnScreen(first, segmentsOfFirst[i]);
        const Vec2d end = locateOnScreen(first, segmentsOfFirst[i], SegmentEnd::End);
        grid.forCells(SpatialGrid::min(start, end), SpatialGrid::max(start, end), [&](std::size_t cellIndex) {
            for (const std::uint32_t j : grid.at(cellIndex)) pairs.emplace_back(i, j);
        });
    }
    std::ranges::sort(pairs);
    const auto [last, end] = std::ranges::unique(pairs);
    pairs.erase(last, end);

    std::vector<Candidate> candidates;
    for (const auto& [i, j] : pairs) {
        const Vec2d firstStart = locateOnScreen(first, segmentsOfFirst[i]);
        const Vec2d firstDirection = locateOnScreen(first, segmentsOfFirst[i], SegmentEnd::End) - firstStart;
        const Vec2d secondStart = locateOnScreen(second, segmentsOfSecond[j]);
        const Vec2d secondDirection = locateOnScreen(second, segmentsOfSecond[j], SegmentEnd::End) - secondStart;
        const double denominator = computeCrossProduct(firstDirection, secondDirection);
        const bool parallel = std::abs(denominator) <= 1e-12 * firstDirection.length() * secondDirection.length();
        if (parallel) continue;
        const double alongFirst = computeCrossProduct(secondStart - firstStart, secondDirection) / denominator;
        const double alongSecond = computeCrossProduct(secondStart - firstStart, firstDirection) / denominator;
        if (!isWithinBothSegments(alongFirst, alongSecond)) continue;
        candidates.push_back({segmentsOfFirst[i], segmentsOfSecond[j], alongFirst, alongSecond,
                              firstStart + alongFirst * firstDirection});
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
    int movedLast = 0;  // +1: high moved last time, −1: low moved
    for (int i = 0; i < kMaxIterations; ++i) {
        root = (low * residualAtHigh - high * residualAtLow) / (residualAtHigh - residualAtLow);
        if (!(root > std::min(low, high) && root < std::max(low, high))) root = 0.5 * (low + high);
        const double value = residual(root);
        if (!std::isfinite(value)) return std::nullopt;
        if (value == 0.0) break;
        if (haveSameSign(value, residualAtHigh)) {
            high = root;
            residualAtHigh = value;
            if (movedLast == 1) residualAtLow *= 0.5;
            movedLast = 1;
        } else {
            low = root;
            residualAtLow = value;
            if (movedLast == -1) residualAtHigh *= 0.5;
            movedLast = -1;
        }
        if (isBracketExhausted(low, high)) break;
    }
    const bool isPole = std::abs(residual(root)) > kPoleRatio * scale;
    if (isPole) return std::nullopt;
    return root;
}

/// Solves E(p(s)) = 0 near the crossing at @p along (0 … 1) on segment
/// @p segment of the parametrised @p curve.
[[nodiscard]] std::optional<Vec2d> solveAlong(const CurveShape& curve, Segment segment, double along,
                                              const std::function<double(Vec2d)>& equation,
                                              const PlotTransform& transform) {
    const double s0 = computeParameter(curve, segment, SegmentEnd::Start, transform);
    const double s1 = computeParameter(curve, segment, SegmentEnd::End, transform);
    if (!std::isfinite(s0) || !std::isfinite(s1) || s0 == s1) return std::nullopt;
    const auto residual = [&](double s) { return equation(curve.point(s)); };

    // First a few pixels around the crossing: a long segment (an axis) may
    // hold several roots, and its ends show no sign change between two.
    const double segmentPixels =
        (locateOnScreen(curve, segment, SegmentEnd::End) - locateOnScreen(curve, segment)).length();
    const double sAtCrossing = s0 + along * (s1 - s0);
    std::optional<double> root;
    if (segmentPixels > 2.0 * kMaxShiftPixels) {
        const double reach = kMaxShiftPixels / segmentPixels * (s1 - s0);
        root = findBracketedRoot(residual, sAtCrossing - reach, sAtCrossing + reach);
    }
    // Then the segment, then wider: the polyline's corners are rounded to
    // float, and the crossing may sit right on one.
    if (!root) root = findBracketedRoot(residual, s0, s1);
    if (!root) {
        const double widen = 0.5 * (s1 - s0);
        root = findBracketedRoot(residual, s0 - widen, s1 + widen);
    }
    if (!root) return std::nullopt;
    return curve.point(*root);
}

/// Newton's method for R(x) = 0 in two unknowns, starting at @p guess,
/// with a Jacobian from central differences of steps @p step; converged
/// when a step is below @p tolerance in both unknowns.
template <typename Residual>
[[nodiscard]] std::optional<Vec2d> solveByNewton(const Residual& residual, Vec2d guess, Vec2d step, Vec2d tolerance) {
    const auto isFinite = [](Vec2d value) { return std::isfinite(value.x) && std::isfinite(value.y); };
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
        const Vec2d delta{computeCrossProduct(residualAtGuess, derivativeBySecond) / determinant,
                          computeCrossProduct(derivativeByFirst, residualAtGuess) / determinant};
        guess -= delta;
        if (!isFinite(guess)) return std::nullopt;
        if (std::abs(delta.x) <= tolerance.x && std::abs(delta.y) <= tolerance.y) return guess;
    }
    return std::nullopt;
}

/// The refined point of @p candidate, in basis coordinates.
[[nodiscard]] std::optional<Vec2d> refine(const CurveShape& first, const CurveShape& second, const Candidate& candidate,
                                          const PlotTransform& transform) {
    // A parametrised curve against an equation: one unknown, bracketed.
    if (first.point && second.equation && (!first.equation || !second.point)) {
        return solveAlong(first, candidate.first, candidate.alongFirst, second.equation, transform);
    }
    if (second.point && first.equation) {
        return solveAlong(second, candidate.second, candidate.alongSecond, first.equation, transform);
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
    const double s0 = computeParameter(first, candidate.first, SegmentEnd::Start, transform);
    const double s1 = computeParameter(first, candidate.first, SegmentEnd::End, transform);
    const double t0 = computeParameter(second, candidate.second, SegmentEnd::Start, transform);
    const double t1 = computeParameter(second, candidate.second, SegmentEnd::End, transform);
    const double sSpan = std::abs(s1 - s0);
    const double tSpan = std::abs(t1 - t0);
    if (!(sSpan > 0.0) || !(tSpan > 0.0)) return std::nullopt;
    const Vec2d start{s0 + candidate.alongFirst * (s1 - s0), t0 + candidate.alongSecond * (t1 - t0)};
    const auto solved = solveByNewton([&](Vec2d st) { return first.point(st.x) - second.point(st.y); }, start,
                                      Vec2d(1e-4 * sSpan, 1e-4 * tSpan), Vec2d(1e-9 * sSpan, 1e-9 * tSpan));
    if (!solved) return std::nullopt;
    return first.point(solved->x);
}

}  // namespace

CurveShape functionShape(std::span<const ScreenPolyline> pieces, std::function<double(double)> f) {
    CurveShape shape;
    shape.pieces = pieces;
    shape.point = [f](double u) { return Vec2d{u, f(u)}; };
    shape.equation = [f = std::move(f)](Vec2d point) { return point.y - f(point.x); };
    return shape;
}

CurveShape parametricShape(std::span<const ScreenPolyline> pieces, std::span<const std::vector<double>> parameters,
                           std::function<Vec2d(double)> point) {
    CurveShape shape;
    shape.pieces = pieces;
    shape.parameters = parameters;
    shape.point = std::move(point);
    return shape;
}

CurveShape implicitShape(std::span<const ScreenPolyline> pieces, std::function<double(Vec2d)> f) {
    CurveShape shape;
    shape.pieces = pieces;
    shape.equation = std::move(f);
    return shape;
}

std::vector<ScreenPolyline> axisPieces(int axis, const PlotTransform& transform) {
    const CoordinateRange range = transform.visibleRange();
    // A margin of a whole span either side: the segment is clipped to the
    // canvas by the search anyway.
    const double low = axis == 0 ? range.uMin : range.vMin;
    const double high = axis == 0 ? range.uMax : range.vMax;
    const double span = high - low;
    const auto toScreen = [&](double s) { return transform.toScreen(axis == 0 ? Vec2d{s, 0.0} : Vec2d{0.0, s}); };
    return {ScreenPolyline{toScreen(low - span), toScreen(high + span)}};
}

CurveShape axisShape(int axis, std::span<const ScreenPolyline> pieces) {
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

std::vector<Vec2d> findCurveIntersections(const CurveShape& a, const CurveShape& b, const PlotTransform& transform,
                                          std::size_t limit) {
    std::vector<Vec2d> points;
    std::vector<Vec2d> screens;  ///< where each of points is on screen
    for (const Candidate& candidate : findCandidates(a, b, transform.viewport().canvas())) {
        if (points.size() >= limit) break;
        const std::optional<Vec2d> point = refine(a, b, candidate, transform);
        if (!point) continue;
        const Vec2d screen = transform.toScreenExact(*point);
        if (!std::isfinite(screen.x) || !std::isfinite(screen.y)) continue;
        if ((screen - candidate.screen).length() > kMaxShiftPixels) continue;
        const bool seen = std::ranges::any_of(
            screens, [&](Vec2d other) { return (other - screen).length() < kSamePointPixels; });
        if (seen) continue;
        points.push_back(*point);
        screens.push_back(screen);
    }
    return points;
}

}  // namespace gc::plot
