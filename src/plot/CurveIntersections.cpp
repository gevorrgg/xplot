#include "plot/CurveIntersections.hpp"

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

[[nodiscard]] double cross(Vec2d a, Vec2d b) { return a.x * b.y - a.y * b.x; }

/// One segment of a curve: from pieces[piece][index] to pieces[piece][index + 1].
struct Segment {
    std::uint32_t piece;
    std::uint32_t index;
};

[[nodiscard]] std::vector<Segment> segmentsOf(std::span<const ScreenPolyline> pieces) {
    std::vector<Segment> segments;
    for (std::size_t p = 0; p < pieces.size(); ++p) {
        for (std::size_t k = 0; k + 1 < pieces[p].size(); ++k) {
            segments.push_back({static_cast<std::uint32_t>(p), static_cast<std::uint32_t>(k)});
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
        const int x0 = std::max(0, cell(low.x - m_origin.x));
        const int y0 = std::max(0, cell(low.y - m_origin.y));
        const int x1 = std::min(m_columns - 1, cell(high.x - m_origin.x));
        const int y1 = std::min(m_rows - 1, cell(high.y - m_origin.y));
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) visit(static_cast<std::size_t>(y) * static_cast<std::size_t>(m_columns) + static_cast<std::size_t>(x));
        }
    }

    void insert(std::uint32_t segment, Vec2d a, Vec2d b) {
        forCells(min(a, b), max(a, b), [&](std::size_t c) { m_cells[c].push_back(segment); });
    }

    [[nodiscard]] std::span<const std::uint32_t> at(std::size_t c) const { return m_cells[c]; }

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
    Segment a;
    Segment b;
    double alongA;  ///< 0 … 1 from the start of a's segment
    double alongB;
    Vec2d screen;
};

[[nodiscard]] Vec2d screenPoint(const CurveShape& curve, Segment s, std::uint32_t offset = 0) {
    return Vec2d(curve.pieces[s.piece][s.index + offset]);
}

/// Crossings of the polylines of @p a and @p b on screen.
[[nodiscard]] std::vector<Candidate> findCandidates(const CurveShape& a, const CurveShape& b,
                                                    const sf::FloatRect& canvas) {
    const std::vector<Segment> segmentsA = segmentsOf(a.pieces);
    const std::vector<Segment> segmentsB = segmentsOf(b.pieces);
    if (segmentsA.empty() || segmentsB.empty()) return {};

    SpatialGrid grid(canvas);
    for (std::uint32_t j = 0; j < segmentsB.size(); ++j) {
        grid.insert(j, screenPoint(b, segmentsB[j]), screenPoint(b, segmentsB[j], 1));
    }

    // Segment pairs sharing several cells are met several times: collect
    // the pairs first, then test each once.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> pairs;
    for (std::uint32_t i = 0; i < segmentsA.size(); ++i) {
        const Vec2d p0 = screenPoint(a, segmentsA[i]);
        const Vec2d p1 = screenPoint(a, segmentsA[i], 1);
        grid.forCells(SpatialGrid::min(p0, p1), SpatialGrid::max(p0, p1), [&](std::size_t c) {
            for (const std::uint32_t j : grid.at(c)) pairs.emplace_back(i, j);
        });
    }
    std::ranges::sort(pairs);
    const auto [last, end] = std::ranges::unique(pairs);
    pairs.erase(last, end);

    std::vector<Candidate> candidates;
    for (const auto& [i, j] : pairs) {
        const Vec2d p = screenPoint(a, segmentsA[i]);
        const Vec2d r = screenPoint(a, segmentsA[i], 1) - p;
        const Vec2d q = screenPoint(b, segmentsB[j]);
        const Vec2d s = screenPoint(b, segmentsB[j], 1) - q;
        const double denominator = cross(r, s);
        if (std::abs(denominator) <= 1e-12 * r.length() * s.length()) continue;  // parallel
        const double alongA = cross(q - p, s) / denominator;
        const double alongB = cross(q - p, r) / denominator;
        constexpr double kSlack = 1e-9;
        if (alongA < -kSlack || alongA > 1.0 + kSlack || alongB < -kSlack || alongB > 1.0 + kSlack) continue;
        candidates.push_back({segmentsA[i], segmentsB[j], alongA, alongB, p + alongA * r});
    }
    return candidates;
}

/// The parameter s of @p curve at point @p offset of segment @p segment.
[[nodiscard]] double parameterAt(const CurveShape& curve, Segment segment, std::uint32_t offset,
                                 const PlotTransform& transform) {
    if (!curve.parameters.empty()) return curve.parameters[segment.piece][segment.index + offset];
    const Vec2d p = transform.toCoordinates(curve.pieces[segment.piece][segment.index + offset]);
    return curve.parameterAxis == 0 ? p.x : p.y;
}

/// A root of @p h in [lo, hi] where it changes sign, by the Illinois
/// variant of false position; nothing without a sign change, or across a pole.
template <typename H>
[[nodiscard]] std::optional<double> bracketedRoot(const H& h, double lo, double hi) {
    double hLo = h(lo);
    double hHi = h(hi);
    if (!std::isfinite(hLo) || !std::isfinite(hHi)) return std::nullopt;
    if (hLo == 0.0) return lo;
    if (hHi == 0.0) return hi;
    if ((hLo > 0.0) == (hHi > 0.0)) return std::nullopt;
    const double scale = std::max(std::abs(hLo), std::abs(hHi));

    double root = lo;
    int side = 0;
    for (int i = 0; i < kMaxIterations; ++i) {
        root = (lo * hHi - hi * hLo) / (hHi - hLo);
        if (!(root > std::min(lo, hi) && root < std::max(lo, hi))) root = 0.5 * (lo + hi);
        const double value = h(root);
        if (!std::isfinite(value)) return std::nullopt;
        if (value == 0.0) break;
        if ((value > 0.0) == (hHi > 0.0)) {
            hi = root;
            hHi = value;
            if (side == 1) hLo *= 0.5;
            side = 1;
        } else {
            lo = root;
            hLo = value;
            if (side == -1) hHi *= 0.5;
            side = -1;
        }
        if (std::abs(hi - lo) <= 4.0 * std::numeric_limits<double>::epsilon() * std::max(std::abs(lo), std::abs(hi))) {
            break;
        }
    }
    if (std::abs(h(root)) > kPoleRatio * scale) return std::nullopt;
    return root;
}

/// Solves E(p(s)) = 0 near the crossing at @p along (0 … 1) on segment
/// @p segment of the parametrised @p curve.
[[nodiscard]] std::optional<Vec2d> solveAlong(const CurveShape& curve, Segment segment, double along,
                                              const std::function<double(Vec2d)>& equation,
                                              const PlotTransform& transform) {
    const double s0 = parameterAt(curve, segment, 0, transform);
    const double s1 = parameterAt(curve, segment, 1, transform);
    if (!std::isfinite(s0) || !std::isfinite(s1) || s0 == s1) return std::nullopt;
    const auto h = [&](double s) { return equation(curve.point(s)); };

    // First a few pixels around the crossing: a long segment (an axis) may
    // hold several roots, and its ends show no sign change between two.
    const double pixels = (screenPoint(curve, segment, 1) - screenPoint(curve, segment)).length();
    const double s = s0 + along * (s1 - s0);
    std::optional<double> root;
    if (pixels > 2.0 * kMaxShiftPixels) {
        const double reach = kMaxShiftPixels / pixels * (s1 - s0);
        root = bracketedRoot(h, s - reach, s + reach);
    }
    // Then the segment, then wider: the polyline's corners are rounded to
    // float, and the crossing may sit right on one.
    if (!root) root = bracketedRoot(h, s0, s1);
    if (!root) {
        const double widen = 0.5 * (s1 - s0);
        root = bracketedRoot(h, s0 - widen, s1 + widen);
    }
    if (!root) return std::nullopt;
    return curve.point(*root);
}

/// Newton's method for R(x) = 0 in two unknowns, with a Jacobian from
/// central differences of steps @p step; converged when a step is below
/// @p tolerance in both unknowns.
template <typename R>
[[nodiscard]] std::optional<Vec2d> newton(const R& residual, Vec2d x, Vec2d step, Vec2d tolerance) {
    for (int i = 0; i < kMaxIterations / 2; ++i) {
        const Vec2d r = residual(x);
        if (!std::isfinite(r.x) || !std::isfinite(r.y)) return std::nullopt;
        if (r.x == 0.0 && r.y == 0.0) return x;
        const Vec2d du = (residual(x + Vec2d(step.x, 0.0)) - residual(x - Vec2d(step.x, 0.0))) / (2.0 * step.x);
        const Vec2d dv = (residual(x + Vec2d(0.0, step.y)) - residual(x - Vec2d(0.0, step.y))) / (2.0 * step.y);
        const double det = cross(du, dv);
        if (!std::isfinite(det) || det == 0.0) return std::nullopt;
        // Solve [du dv]·δ = r by Cramer's rule.
        const Vec2d delta{cross(r, dv) / det, cross(du, r) / det};
        x -= delta;
        if (!std::isfinite(x.x) || !std::isfinite(x.y)) return std::nullopt;
        if (std::abs(delta.x) <= tolerance.x && std::abs(delta.y) <= tolerance.y) return x;
    }
    return std::nullopt;
}

/// The refined point of @p candidate, in basis coordinates.
[[nodiscard]] std::optional<Vec2d> refine(const CurveShape& a, const CurveShape& b, const Candidate& candidate,
                                          const PlotTransform& transform) {
    // A parametrised curve against an equation: one unknown, bracketed.
    if (a.point && b.equation && (!a.equation || !b.point)) {
        return solveAlong(a, candidate.a, candidate.alongA, b.equation, transform);
    }
    if (b.point && a.equation) return solveAlong(b, candidate.b, candidate.alongB, a.equation, transform);

    if (a.equation && b.equation) {
        // Two implicit curves: E₁(u, v) = E₂(u, v) = 0.
        const sf::Vector2f screen(candidate.screen);
        const Vec2d start = transform.toCoordinates(screen);
        const Vec2d right = transform.toCoordinates(screen + sf::Vector2f(1.0f, 0.0f)) - start;
        const Vec2d down = transform.toCoordinates(screen + sf::Vector2f(0.0f, 1.0f)) - start;
        const double pixel = std::max({std::abs(right.x), std::abs(right.y), std::abs(down.x), std::abs(down.y)});
        return newton([&](Vec2d p) { return Vec2d{a.equation(p), b.equation(p)}; }, start,
                      Vec2d(1e-4 * pixel, 1e-4 * pixel), Vec2d(1e-9 * pixel, 1e-9 * pixel));
    }

    // Two parametric curves: p₁(s) = p₂(t).
    const double s0 = parameterAt(a, candidate.a, 0, transform);
    const double s1 = parameterAt(a, candidate.a, 1, transform);
    const double t0 = parameterAt(b, candidate.b, 0, transform);
    const double t1 = parameterAt(b, candidate.b, 1, transform);
    const double ds = std::abs(s1 - s0);
    const double dt = std::abs(t1 - t0);
    if (!(ds > 0.0) || !(dt > 0.0)) return std::nullopt;
    const Vec2d start{s0 + candidate.alongA * (s1 - s0), t0 + candidate.alongB * (t1 - t0)};
    const auto solved = newton([&](Vec2d st) { return a.point(st.x) - b.point(st.y); }, start,
                               Vec2d(1e-4 * ds, 1e-4 * dt), Vec2d(1e-9 * ds, 1e-9 * dt));
    if (!solved) return std::nullopt;
    return a.point(solved->x);
}

}  // namespace

CurveShape functionShape(std::span<const ScreenPolyline> pieces, std::function<double(double)> f) {
    CurveShape shape;
    shape.pieces = pieces;
    shape.point = [f](double u) { return Vec2d{u, f(u)}; };
    shape.equation = [f = std::move(f)](Vec2d p) { return p.y - f(p.x); };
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
    const auto at = [&](double s) { return transform.toScreen(axis == 0 ? Vec2d{s, 0.0} : Vec2d{0.0, s}); };
    return {ScreenPolyline{at(low - span), at(high + span)}};
}

CurveShape axisShape(int axis, std::span<const ScreenPolyline> pieces) {
    CurveShape shape;
    shape.pieces = pieces;
    shape.parameterAxis = axis;
    if (axis == 0) {
        shape.point = [](double u) { return Vec2d{u, 0.0}; };
        shape.equation = [](Vec2d p) { return p.y; };
    } else {
        shape.point = [](double v) { return Vec2d{0.0, v}; };
        shape.equation = [](Vec2d p) { return p.x; };
    }
    return shape;
}

std::vector<Vec2d> findCurveIntersections(const CurveShape& a, const CurveShape& b, const PlotTransform& transform,
                                          std::size_t limit) {
    std::vector<Vec2d> points;
    std::vector<Vec2d> screens;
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
