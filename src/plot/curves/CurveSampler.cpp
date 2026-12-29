#include "plot/curves/CurveSampler.hpp"

#include "plot/curves/ImplicitCurve.hpp"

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

// --- Jumps ------------------------------------------------------------------

/// Neighbouring points further apart than this (in pixels) are checked for
/// a jump between them...
constexpr double kJumpCheckPixels = 4.0;
/// ...by halving the segment, keeping the half that changes more, until it
/// is this short — then the curve is continuous there...
constexpr double kContinuousPixels = 2.0;
/// ...or until it has been halved this many times: then it is a jump, a
/// discontinuity like that of floor(x), and the line is broken there. 20
/// halvings tell `atan(100000x)`, which rises 300 px within 1/100 px, from
/// a jump (it needs 18); they place a jump to a millionth of a pixel. A
/// check runs at most once per pair of neighbouring samples, so a function
/// costs at most this many evaluations per sample more, however many
/// jumps it has.
constexpr int kJumpBisectionSteps = 20;

/// A point of the graph of a function: u and v = f(u).
struct GraphPoint {
    double u;
    double v;
};

/// Where a function jumps: the last point before the jump and the first after.
struct Jump {
    GraphPoint before;
    GraphPoint after;
};

/// Points of a function's graph on screen, with v clamped to a few visible
/// ranges around the visible one.
class ClampedScreen {
public:
    explicit ClampedScreen(const PlotTransform& transform) : m_transform(transform), m_range(transform.visibleRange()) {
        const double vSpan = m_range.vMax - m_range.vMin;
        m_vLow = m_range.vMin - kOverscan * vSpan;
        m_vHigh = m_range.vMax + kOverscan * vSpan;
    }

    [[nodiscard]] const CoordinateRange& visibleRange() const { return m_range; }

    // Clamping v (not the screen position) keeps the point on its own
    // grid line u = const, so the direction of the curve stays right.
    [[nodiscard]] sf::Vector2f toScreen(GraphPoint point) const {
        return m_transform.toScreen({point.u, std::clamp(point.v, m_vLow, m_vHigh)});
    }

    /// How far apart two points are on screen, in pixels.
    [[nodiscard]] double distance(GraphPoint a, GraphPoint b) const {
        return static_cast<double>((toScreen(b) - toScreen(a)).length());
    }

private:
    const PlotTransform& m_transform;
    CoordinateRange m_range;
    double m_vLow = 0.0;
    double m_vHigh = 0.0;
};

/// Tells jumps of a function from steep stretches; see kJumpBisectionSteps.
class JumpFinder {
public:
    JumpFinder(const std::function<double(double)>& f, const ClampedScreen& screen) : m_f(f), m_screen(screen) {}

    /// The jump between two neighbouring points of the graph, if there is one.
    [[nodiscard]] std::optional<Jump> find(GraphPoint before, GraphPoint after) const {
        for (int step = 0; step < kJumpBisectionSteps; ++step) {
            if (m_screen.distance(before, after) <= kContinuousPixels) return std::nullopt;
            const double u = before.u + (after.u - before.u) / 2.0;
            if (u <= before.u || u >= after.u) break;  // adjacent doubles
            const GraphPoint middle{u, m_f(u)};
            if (!std::isfinite(middle.v)) break;  // undefined in between: a gap
            if (m_screen.distance(before, middle) >= m_screen.distance(middle, after)) {
                after = middle;
            } else {
                before = middle;
            }
        }
        return Jump{before, after};
    }

private:
    const std::function<double(double)>& m_f;
    const ClampedScreen& m_screen;
};

/// Joins the samples of a function into polylines; see buildPolylines().
class PolylineBuilder {
public:
    PolylineBuilder(const PlotTransform& transform, const std::function<double(double)>& f) : m_screen(transform) {
        if (f) m_jumps.emplace(f, m_screen);
    }
    PolylineBuilder(const PolylineBuilder&) = delete;  // m_jumps refers to m_screen
    PolylineBuilder& operator=(const PolylineBuilder&) = delete;

    /// Adds the next sample, NaN where the function is undefined.
    void add(GraphPoint point) {
        if (!std::isfinite(point.v)) {
            finishPiece();
            return;
        }
        const Side side = sideOf(point.v, m_screen.visibleRange());
        if (!m_current.empty()) breakIfDiscontinuous(point, side);
        m_previous = point;
        m_previousSide = side;
        m_current.push_back(m_screen.toScreen(point));
    }

    [[nodiscard]] std::vector<ScreenPolyline> finish() {
        finishPiece();
        return std::move(m_pieces);
    }

private:
    /// Ends the current piece between the previous sample and @p point if
    /// the curve does not go on from one to the other.
    void breakIfDiscontinuous(GraphPoint point, Side side) {
        if (crossesAsymptote(m_previousSide, side)) {
            finishPiece();
            return;
        }
        if (!m_jumps || m_screen.distance(m_previous, point) <= kJumpCheckPixels) return;
        if (const auto jump = m_jumps->find(m_previous, point)) breakAtJump(*jump, point);
    }

    void breakAtJump(const Jump& jump, GraphPoint point) {
        // Each step reaches up to the jump, as close as halving got.
        if (jump.before.u != m_previous.u) m_current.push_back(m_screen.toScreen(jump.before));
        finishPiece();
        if (jump.after.u != point.u) m_current.push_back(m_screen.toScreen(jump.after));
    }

    void finishPiece() {
        if (m_current.size() >= 2) m_pieces.push_back(std::move(m_current));
        m_current.clear();
    }

    ClampedScreen m_screen;
    std::optional<JumpFinder> m_jumps;  ///< none without a way to evaluate the function
    std::vector<ScreenPolyline> m_pieces;
    ScreenPolyline m_current;
    GraphPoint m_previous{};  ///< the last sample added, while m_current is not empty
    Side m_previousSide = Side::Inside;
};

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
                if (length > kMaxSegmentPixels) breakAtJump(ta, *a, tb, *b, length);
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

    /// A segment that halving did not make short: if the curve jumps on
    /// it (`(floor(t), t)`), breaks the piece there. To tell a jump from a
    /// fast stretch the segment is halved further, keeping the half that
    /// moves more: a jump stays as long, a continuous curve gets shorter.
    void breakAtJump(const double tStart, Vec2d a, const double tEnd, Vec2d b, double length) {
        double ta = tStart;
        double tb = tEnd;
        if (m_evaluations >= kMaxParametricPoints) {
            // No evaluations left to check: only a very long segment is a jump.
            if (length > m_jump) finishPiece();
            return;
        }
        for (int step = 0; step < kJumpBisectionSteps; ++step) {
            if ((b - a).length() <= kMaxSegmentPixels) return;  // continuous
            if (m_evaluations >= kMaxParametricPoints) {
                // Out of evaluations halfway: only a very long segment is a jump.
                if (length > m_jump) finishPiece();
                return;
            }
            const double tm = ta + (tb - ta) / 2.0;
            if (tm <= ta || tm >= tb) break;  // adjacent doubles
            const std::optional<Vec2d> m = screenAt(tm);
            if (!m) break;  // undefined in between: a gap
            if ((*m - a).length() >= (b - *m).length()) {
                tb = tm;
                b = *m;
            } else {
                ta = tm;
                a = *m;
            }
        }
        // Each side reaches up to the jump, as close as halving got. (The
        // caller adds the end of the segment.)
        if (ta != tStart) add(ta, a);
        finishPiece();
        if (tb != tEnd) add(tb, b);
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
                                           const PlotTransform& transform, const std::function<double(double)>& f) {
    PolylineBuilder builder(transform, f);
    for (std::size_t n = 0; n < values.size(); ++n) builder.add({grid.u(n), values[n]});
    return builder.finish();
}

std::vector<ScreenPolyline> sampleCurve(const Graph& graph, const PlotTransform& transform) {
    if (graph.kind() == Graph::Kind::Implicit)
        return traceImplicit(*graph.expression_pool(), transform);
    if (graph.isParametric()) {
        return sampleParametric([&graph](double t) { return graph.evaluatePoint(t); }, graph.range(), transform);
    }
    const SampleGrid grid = sampleGrid(transform);
    std::vector<double> values(grid.count);
    for (std::size_t n = 0; n < grid.count; ++n) values[n] = graph.evaluate(grid.u(n));
    return buildPolylines(grid, values, transform, [&graph](double u) { return graph.evaluate(u); });
}

}  // namespace gc::plot
