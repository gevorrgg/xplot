#include "plot/CurveSampler.hpp"

#include "plot/ImplicitCurve.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace gc::plot {
namespace {

/// Values of f are clamped to this many visible v-ranges beyond the visible
/// range: far enough to keep slopes right, close enough for float precision.
constexpr double kOverscan = 4.0;

/// Upper bound on samples per curve. Reached only for very flat bases,
/// whose visible u-range is long compared to the pixels along î.
constexpr double kMaxSamples = 20000.0;

enum class Side { Above, Inside, Below };

/// Where v lies relative to the visible v-range. With the standard basis
/// this is exactly "above / on / below the canvas".
Side sideOf(double v, const CoordinateRange& range) {
    if (v > range.vMax) return Side::Above;
    if (v < range.vMin) return Side::Below;
    return Side::Inside;
}

/// A jump straight from above the visible range to below it (or back)
/// between neighbouring samples is treated as an asymptote, not as a
/// steep line.
bool crossesAsymptote(Side previous, Side current) {
    return (previous == Side::Above && current == Side::Below) ||
           (previous == Side::Below && current == Side::Above);
}

// --- Parametric curves ---------------------------------------------------------

/// Evenly spaced values of t to start from.
constexpr int kParametricBaseSamples = 600;

/// Segments longer than this (in pixels) are halved...
constexpr double kMaxSegmentPixels = 3.0;
/// ...at most this many times...
constexpr int kMaxRefineDepth = 10;
/// ...and with at most this many points per curve in all.
constexpr std::size_t kMaxParametricPoints = 200000;

/// Screen points are clamped to this many canvas sizes around the canvas.
constexpr double kScreenOverscan = 4.0;

/// Traces one parametric curve; see sampleParametric().
class ParametricTracer {
public:
    ParametricTracer(const std::function<Vec2d(double)>& point, const PlotTransform& transform)
        : m_point(point), m_transform(transform) {
        const sf::FloatRect canvas = transform.viewport().canvas();
        const Vec2d size(canvas.size);
        m_low = Vec2d(canvas.position) - kScreenOverscan * size;
        m_high = Vec2d(canvas.position) + (1.0 + kScreenOverscan) * size;
        // A segment that stays this long after all the halving is a jump.
        m_jump = std::max(size.x, size.y) / 8.0;
    }

    ParametricTrace run(TRange range) {
        const double t0 = std::min(range.min, range.max);
        const double t1 = std::max(range.min, range.max);
        if (!std::isfinite(t0) || !std::isfinite(t1) || t0 == t1) return {};

        double previousT = t0;
        std::optional<Vec2d> previous = screenAt(t0);
        add(t0, previous);
        for (int n = 1; n <= kParametricBaseSamples; ++n) {
            const double t = t0 + (t1 - t0) * n / kParametricBaseSamples;
            const std::optional<Vec2d> current = screenAt(t);
            refine(previousT, previous, t, current, 0);
            previousT = t;
            previous = current;
        }
        finishPiece();
        return std::move(m_trace);
    }

private:
    /// The curve's point at @p t on screen, or nothing where it is undefined.
    std::optional<Vec2d> screenAt(double t) {
        ++m_evaluations;
        const Vec2d p = m_point(t);
        if (!std::isfinite(p.x) || !std::isfinite(p.y)) return std::nullopt;
        const Vec2d screen = m_transform.toScreenExact(p);
        if (!std::isfinite(screen.x) || !std::isfinite(screen.y)) return std::nullopt;
        return Vec2d{std::clamp(screen.x, m_low.x, m_high.x), std::clamp(screen.y, m_low.y, m_high.y)};
    }

    /// Adds the part of the curve after @p a up to and including @p b.
    void refine(double ta, std::optional<Vec2d> a, double tb, std::optional<Vec2d> b, int depth) {
        const bool canSplit = depth < kMaxRefineDepth && m_evaluations < kMaxParametricPoints;
        if (a && b) {
            const double length = (*b - *a).length();
            if (length <= kMaxSegmentPixels || !canSplit) {
                if (length > m_jump) finishPiece();  // did not converge: a jump
                add(tb, b);
                return;
            }
        } else if (!a && !b) {
            add(tb, b);  // undefined on the whole segment, as far as samples show
            return;
        } else if (!canSplit) {
            add(tb, b);  // the edge of where the curve is defined, found closely enough
            return;
        }

        const double tm = 0.5 * (ta + tb);
        const std::optional<Vec2d> m = screenAt(tm);
        refine(ta, a, tm, m, depth + 1);
        refine(tm, m, tb, b, depth + 1);
    }

    void add(double t, std::optional<Vec2d> point) {
        if (!point) {
            finishPiece();
            return;
        }
        m_current.emplace_back(static_cast<float>(point->x), static_cast<float>(point->y));
        m_currentT.push_back(t);
    }

    void finishPiece() {
        if (m_current.size() >= 2) {
            m_trace.pieces.push_back(std::move(m_current));
            m_trace.parameters.push_back(std::move(m_currentT));
        }
        m_current.clear();
        m_currentT.clear();
    }

    const std::function<Vec2d(double)>& m_point;
    const PlotTransform& m_transform;
    Vec2d m_low;
    Vec2d m_high;
    double m_jump = 0.0;
    std::size_t m_evaluations = 0;
    ScreenPolyline m_current;
    std::vector<double> m_currentT;
    ParametricTrace m_trace;
};

}  // namespace

ParametricTrace traceParametric(const std::function<Vec2d(double)>& point, TRange range,
                                const PlotTransform& transform) {
    return ParametricTracer(point, transform).run(range);
}

std::vector<ScreenPolyline> sampleParametric(const std::function<Vec2d(double)>& point, TRange range,
                                             const PlotTransform& transform) {
    return traceParametric(point, range, transform).pieces;
}

SampleGrid sampleGrid(const PlotTransform& transform) {
    const CoordinateRange range = transform.visibleRange();
    double step = 1.0 / transform.pixelsPerUnitU();
    const double first = range.uMin - step;
    const double span = range.uMax - range.uMin + 2.0 * step;
    step = std::max(step, span / kMaxSamples);
    return {first, step, static_cast<std::size_t>(std::ceil(span / step)) + 1};
}

std::vector<ScreenPolyline> buildPolylines(const SampleGrid& grid, std::span<const double> values,
                                           const PlotTransform& transform) {
    const CoordinateRange range = transform.visibleRange();
    const double vSpan = range.vMax - range.vMin;
    const double vLow = range.vMin - kOverscan * vSpan;
    const double vHigh = range.vMax + kOverscan * vSpan;

    std::vector<ScreenPolyline> pieces;
    ScreenPolyline current;
    Side previousSide = Side::Inside;

    const auto finishPiece = [&] {
        if (current.size() >= 2) pieces.push_back(std::move(current));
        current.clear();
    };

    for (std::size_t n = 0; n < values.size(); ++n) {
        const double v = values[n];
        if (!std::isfinite(v)) {
            finishPiece();
            continue;
        }

        const Side side = sideOf(v, range);
        if (!current.empty() && crossesAsymptote(previousSide, side)) finishPiece();
        previousSide = side;

        // Clamping v (not the screen position) keeps the point on its own
        // grid line u = const, so the direction of the curve stays right.
        current.push_back(transform.toScreen({grid.u(n), std::clamp(v, vLow, vHigh)}));
    }
    finishPiece();

    return pieces;
}

std::vector<ScreenPolyline> sampleCurve(const Graph& graph, const PlotTransform& transform) {
    if (graph.kind() == Graph::Kind::Implicit) return traceImplicit(*graph.evaluators(), transform);
    if (graph.isParametric()) {
        return sampleParametric([&graph](double t) { return graph.evaluatePoint(t); }, graph.range(), transform);
    }
    const SampleGrid grid = sampleGrid(transform);
    std::vector<double> values(grid.count);
    for (std::size_t n = 0; n < grid.count; ++n) values[n] = graph.evaluate(grid.u(n));
    return buildPolylines(grid, values, transform);
}

}  // namespace gc::plot
