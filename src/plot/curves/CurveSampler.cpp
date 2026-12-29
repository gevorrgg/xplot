#include "plot/curves/CurveSampler.hpp"

#include "plot/curves/ImplicitCurve.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace gc::plot {
namespace {

/// Values of f are clamped to this many visible v-ranges beyond the visible
/// range: far enough to keep slopes right, close enough for float precision.
constexpr double overscan = 4.0;

/// Upper bound on samples per curve. Reached only for very flat bases,
/// whose visible u-range is long compared to the pixels along î.
constexpr double max_samples = 20000.0;

enum class Side { Above, Inside, Below };

Side find_side(double v, const CoordinateRange& range);
bool crosses_asymptote(Side previous, Side current);

// --- Jumps ------------------------------------------------------------------

/// Neighbouring points further apart than this (in pixels) are checked for
/// a jump between them...
constexpr double jump_check_pixels = 4.0;
/// ...by halving the segment, keeping the half that changes more, until it
/// is this short — then the curve is continuous there...
constexpr double continuous_pixels = 2.0;
/// ...or until it has been halved this many times: then it is a jump, a
/// discontinuity like that of floor(x), and the line is broken there. 20
/// halvings tell `atan(100000x)`, which rises 300 px within 1/100 px, from
/// a jump (it needs 18); they place a jump to a millionth of a pixel. A
/// check runs at most once per pair of neighbouring samples, so a function
/// costs at most this many evaluations per sample more, however many
/// jumps it has.
constexpr int jump_bisection_steps = 20;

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
    explicit ClampedScreen(const PlotTransform& transform)
        : m_transform(transform), m_range(transform.visible_range()) {
        const double v_span = m_range.v_max - m_range.v_min;
        m_v_low = m_range.v_min - overscan * v_span;
        m_v_high = m_range.v_max + overscan * v_span;
    }

    [[nodiscard]] const CoordinateRange& visible_range() const { return m_range; }

    // Clamping v (not the screen position) keeps the point on its own
    // grid line u = const, so the direction of the curve stays right.
    [[nodiscard]] sf::Vector2f to_screen(GraphPoint point) const {
        return m_transform.to_screen({point.u, std::clamp(point.v, m_v_low, m_v_high)});
    }

    /// How far apart two points are on screen, in pixels.
    [[nodiscard]] double distance(GraphPoint first, GraphPoint second) const {
        return static_cast<double>((to_screen(second) - to_screen(first)).length());
    }

private:
    const PlotTransform& m_transform;
    CoordinateRange m_range;
    double m_v_low = 0.0;
    double m_v_high = 0.0;
};

/// Tells jumps of a function from steep stretches; see jump_bisection_steps.
class JumpFinder {
public:
    JumpFinder(const std::function<double(double)>& function, const ClampedScreen& screen)
        : m_function(function), m_screen(screen) {}

    /// The jump between two neighbouring points of the graph, if there is one.
    [[nodiscard]] std::optional<Jump> find_jump(GraphPoint before, GraphPoint after) const {
        for (int step = 0; step < jump_bisection_steps; ++step) {
            if (m_screen.distance(before, after) <= continuous_pixels) return std::nullopt;
            const double u = before.u + (after.u - before.u) / 2.0;
            if (u <= before.u || u >= after.u) break;  // adjacent doubles
            const GraphPoint middle{u, m_function(u)};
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
    const std::function<double(double)>& m_function;
    const ClampedScreen& m_screen;
};

/// Joins the samples of a function into polylines; see build_polylines().
class PolylineBuilder {
public:
    PolylineBuilder(const PlotTransform& transform, const std::function<double(double)>& function)
        : m_screen(transform) {
        if (function) m_jump_finder.emplace(function, m_screen);
    }
    PolylineBuilder(const PolylineBuilder&) = delete;  // m_jump_finder refers to m_screen
    PolylineBuilder& operator=(const PolylineBuilder&) = delete;

    /// Adds the next sample, NaN where the function is undefined.
    void add_sample(GraphPoint point) {
        if (!std::isfinite(point.v)) {
            finish_piece();
            return;
        }
        const Side side = find_side(point.v, m_screen.visible_range());
        if (!m_current.empty()) break_if_discontinuous(point, side);
        m_previous = point;
        m_previous_side = side;
        m_current.push_back(m_screen.to_screen(point));
    }

    [[nodiscard]] std::vector<ScreenPolyline> finish() {
        finish_piece();
        return std::move(m_pieces);
    }

private:
    void finish_piece() {
        if (m_current.size() >= 2) m_pieces.push_back(std::move(m_current));
        m_current.clear();
    }

    /// Ends the current piece between the previous sample and @p point if
    /// the curve does not go on from one to the other.
    void break_if_discontinuous(GraphPoint point, Side side) {
        if (crosses_asymptote(m_previous_side, side)) {
            finish_piece();
            return;
        }
        if (!m_jump_finder || m_screen.distance(m_previous, point) <= jump_check_pixels) return;
        if (const auto jump = m_jump_finder->find_jump(m_previous, point))
            break_at_jump(*jump, point);
    }

    void break_at_jump(const Jump& jump, GraphPoint point) {
        // Each step reaches up to the jump, as close as halving got.
        if (jump.before.u != m_previous.u) m_current.push_back(m_screen.to_screen(jump.before));
        finish_piece();
        if (jump.after.u != point.u) m_current.push_back(m_screen.to_screen(jump.after));
    }

    ClampedScreen m_screen;
    std::optional<JumpFinder> m_jump_finder;  ///< none without a way to evaluate the function
    std::vector<ScreenPolyline> m_pieces;
    ScreenPolyline m_current;
    GraphPoint m_previous{};  ///< the last sample added, while m_current is not empty
    Side m_previous_side = Side::Inside;
};

// --- Parametric curves ---------------------------------------------------------

/// Evenly spaced values of t to start from.
constexpr int parametric_base_samples = 600;

/// Segments longer than this (in pixels) are halved...
constexpr double max_segment_pixels = 3.0;
/// ...at most this many times...
constexpr int max_refine_depth = 10;
/// ...and with at most this many points per curve in all.
constexpr std::size_t max_parametric_points = 200000;

/// Screen points are clamped to this many canvas sizes around the canvas.
constexpr double screen_overscan = 4.0;

/// Traces one parametric curve; see sample_parametric().
class ParametricTracer {
public:
    ParametricTracer(const std::function<Vec2d(double)>& point, const PlotTransform& transform)
        : m_point(point), m_transform(transform) {
        const sf::FloatRect canvas = transform.viewport().canvas();
        const Vec2d size(canvas.size);
        m_min_screen = Vec2d(canvas.position) - screen_overscan * size;
        m_max_screen = Vec2d(canvas.position) + (1.0 + screen_overscan) * size;
        // A segment that stays this long after all the halving is a jump.
        m_jump_length = std::max(size.x, size.y) / 8.0;
    }

    ParametricTrace trace(TRange range) {
        const double first_t = std::min(range.min, range.max);
        const double last_t = std::max(range.min, range.max);
        if (!std::isfinite(first_t) || !std::isfinite(last_t) || first_t == last_t) return {};

        double previous_t = first_t;
        std::optional<Vec2d> previous = screen_at(first_t);
        add_point(first_t, previous);
        for (int sample_index = 1; sample_index <= parametric_base_samples; ++sample_index) {
            const double t = first_t + (last_t - first_t) * sample_index / parametric_base_samples;
            const std::optional<Vec2d> current = screen_at(t);
            refine_segment(previous_t, previous, t, current, 0);
            previous_t = t;
            previous = current;
        }
        finish_piece();
        return std::move(m_trace);
    }

private:
    /// The curve's point at @p t on screen, or nothing where it is undefined.
    std::optional<Vec2d> screen_at(double t) {
        ++m_evaluations;
        const Vec2d point = m_point(t);
        if (!std::isfinite(point.x) || !std::isfinite(point.y)) return std::nullopt;
        const Vec2d screen = m_transform.to_screen_exact(point);
        if (!std::isfinite(screen.x) || !std::isfinite(screen.y)) return std::nullopt;
        return Vec2d{std::clamp(screen.x, m_min_screen.x, m_max_screen.x),
                     std::clamp(screen.y, m_min_screen.y, m_max_screen.y)};
    }

    void add_point(double t, std::optional<Vec2d> point) {
        if (!point) {
            finish_piece();
            return;
        }
        m_current.emplace_back(static_cast<float>(point->x), static_cast<float>(point->y));
        m_current_parameters.push_back(t);
    }

    /// Adds the part of the curve after @p left up to and including @p right.
    void refine_segment(double left_t, std::optional<Vec2d> left, double right_t,
                        std::optional<Vec2d> right, int depth) {
        const bool can_split = depth < max_refine_depth && m_evaluations < max_parametric_points;
        if (left && right) {
            const double length = (*right - *left).length();
            if (length <= max_segment_pixels || !can_split) {
                if (length > max_segment_pixels)
                    break_at_jump(left_t, *left, right_t, *right, length);
                add_point(right_t, right);
                return;
            }
        } else if (!left && !right) {
            add_point(right_t, right);  // undefined on the whole segment, as far as samples show
            return;
        } else if (!can_split) {
            add_point(right_t,
                      right);  // the edge of where the curve is defined, found closely enough
            return;
        }

        const double middle_t = 0.5 * (left_t + right_t);
        const std::optional<Vec2d> middle = screen_at(middle_t);
        refine_segment(left_t, left, middle_t, middle, depth + 1);
        refine_segment(middle_t, middle, right_t, right, depth + 1);
    }

    void finish_piece() {
        if (m_current.size() >= 2) {
            m_trace.pieces.push_back(std::move(m_current));
            m_trace.parameters.push_back(std::move(m_current_parameters));
        }
        m_current.clear();
        m_current_parameters.clear();
    }

    /// A segment that halving did not make short: if the curve jumps on
    /// it (`(floor(t), t)`), breaks the piece there. To tell a jump from a
    /// fast stretch the segment is halved further, keeping the half that
    /// moves more: a jump stays as long, a continuous curve gets shorter.
    void break_at_jump(const double t_start, Vec2d left, const double t_end, Vec2d right,
                       double length) {
        double left_t = t_start;
        double right_t = t_end;
        if (m_evaluations >= max_parametric_points) {
            // No evaluations left to check: only a very long segment is a jump.
            if (length > m_jump_length) finish_piece();
            return;
        }
        for (int step = 0; step < jump_bisection_steps; ++step) {
            if ((right - left).length() <= max_segment_pixels) return;  // continuous
            if (m_evaluations >= max_parametric_points) {
                // Out of evaluations halfway: only a very long segment is a jump.
                if (length > m_jump_length) finish_piece();
                return;
            }
            const double middle_t = left_t + (right_t - left_t) / 2.0;
            if (middle_t <= left_t || middle_t >= right_t) break;  // adjacent doubles
            const std::optional<Vec2d> middle = screen_at(middle_t);
            if (!middle) break;  // undefined in between: a gap
            if ((*middle - left).length() >= (right - *middle).length()) {
                right_t = middle_t;
                right = *middle;
            } else {
                left_t = middle_t;
                left = *middle;
            }
        }
        // Each side reaches up to the jump, as close as halving got. (The
        // caller adds the end of the segment.)
        if (left_t != t_start) add_point(left_t, left);
        finish_piece();
        if (right_t != t_end) add_point(right_t, right);
    }

    const std::function<Vec2d(double)>& m_point;
    const PlotTransform& m_transform;
    Vec2d m_min_screen;
    Vec2d m_max_screen;
    double m_jump_length = 0.0;
    std::size_t m_evaluations = 0;
    ScreenPolyline m_current;
    std::vector<double> m_current_parameters;
    ParametricTrace m_trace;
};

}  // namespace

std::vector<ScreenPolyline> sample_curve(const Graph& graph, const PlotTransform& transform) {
    if (graph.kind() == Graph::Kind::Implicit)
        return plot::trace_implicit(*graph.expression_pool(), transform);
    if (graph.is_parametric()) {
        return sample_parametric([&graph](double t) { return graph.evaluate_point(t); },
                                 graph.range(), transform);
    }
    const SampleGrid grid = make_sample_grid(transform);
    std::vector<double> samples(grid.count);
    for (std::size_t sample_index = 0; sample_index < grid.count; ++sample_index)
        samples[sample_index] = graph.evaluate(grid.u(sample_index));
    return build_polylines(grid, samples, transform,
                           [&graph](double u) { return graph.evaluate(u); });
}

std::vector<ScreenPolyline> sample_parametric(const std::function<Vec2d(double)>& point,
                                              TRange range, const PlotTransform& transform) {
    return trace_parametric(point, range, transform).pieces;
}

ParametricTrace trace_parametric(const std::function<Vec2d(double)>& point, TRange range,
                                 const PlotTransform& transform) {
    return ParametricTracer(point, transform).trace(range);
}

SampleGrid make_sample_grid(const PlotTransform& transform) {
    const CoordinateRange range = transform.visible_range();
    double step = 1.0 / transform.pixels_per_unit_u();
    const double first = range.u_min - step;
    const double span = range.u_max - range.u_min + 2.0 * step;
    step = std::max(step, span / max_samples);
    return {first, step, static_cast<std::size_t>(std::ceil(span / step)) + 1};
}

std::vector<ScreenPolyline> build_polylines(const SampleGrid& grid, std::span<const double> samples,
                                            const PlotTransform& transform,
                                            const std::function<double(double)>& function) {
    PolylineBuilder builder(transform, function);
    for (std::size_t sample_index = 0; sample_index < samples.size(); ++sample_index)
        builder.add_sample({grid.u(sample_index), samples[sample_index]});
    return builder.finish();
}

namespace {

/// Where v lies relative to the visible v-range. With the standard basis
/// this is exactly "above / on / below the canvas".
Side find_side(double v, const CoordinateRange& range) {
    if (v > range.v_max) return Side::Above;
    if (v < range.v_min) return Side::Below;
    return Side::Inside;
}

/// A jump straight from above the visible range to below it (or back)
/// between neighbouring samples is treated as an asymptote, not as a
/// steep line.
bool crosses_asymptote(Side previous, Side current) {
    return (previous == Side::Above && current == Side::Below) ||
           (previous == Side::Below && current == Side::Above);
}

}  // namespace

}  // namespace gc::plot
