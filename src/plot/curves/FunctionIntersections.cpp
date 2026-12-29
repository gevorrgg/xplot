#include "plot/curves/FunctionIntersections.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace gc::plot {
namespace {

using Function = std::function<double(double)>;

/// Bisection steps: each halves the interval, so 64 reach the spacing of
/// doubles from any starting interval.
constexpr int bisection_steps = 64;
constexpr int golden_steps = 80;

/// A difference is "zero" when it is this small relative to the values
/// compared: the remaining difference is rounding error.
constexpr double relative_tolerance = 1e-9;

/// A tangent point is looked for only where |f − g| at a sample is within
/// this many samples' worth of v-change of zero; elsewhere the curves are
/// clearly apart.
constexpr double tangent_candidate = 0.02;

constexpr double inverse_golden_ratio = 0.6180339887498949;

std::optional<double> refine_domain_edge(double outside, double inside, const Function& first,
                                         const Function& second);
bool have_opposite_signs(double first, double second);
std::optional<double> refine_crossing(double left, double right, double difference_at_left,
                                      const Function& first, const Function& second);
std::optional<double> refine_tangent(double left, double right, const Function& first,
                                     const Function& second);
bool is_zero(double difference, double first_value, double second_value);

/// One scan of the samples for the points where f and g meet.
class IntersectionSearch {
public:
    IntersectionSearch(const SampleGrid& grid, std::span<const double> first_samples,
                       std::span<const double> second_samples, const Function& first,
                       const Function& second)
        : m_grid(grid),
          m_first_samples(first_samples),
          m_second_samples(second_samples),
          m_first(first),
          m_second(second),
          m_sample_count(std::min({grid.count, first_samples.size(), second_samples.size()})),
          m_differences(m_sample_count) {
        for (std::size_t sample_index = 0; sample_index < m_sample_count; ++sample_index)
            m_differences[sample_index] =
                first_samples[sample_index] - second_samples[sample_index];
    }

    /// Looks at every sample in order, until @p limit points are found.
    void find_roots(std::size_t limit) {
        for (std::size_t sample_index = 0; sample_index < m_sample_count && m_roots.size() < limit;
             ++sample_index)
            examine_sample(sample_index);
    }

    /// The points found, ordered by u; those where f is undefined dropped.
    [[nodiscard]] std::vector<Vec2d> points() const {
        std::vector<Vec2d> result;
        result.reserve(m_roots.size());
        for (const double u : m_roots) {
            const double v = m_first(u);
            if (std::isfinite(v)) result.push_back({u, v});
        }
        return result;
    }

private:
    /// The kinds of meeting points, looked for at sample @p sample_index and up to the
    /// next, in this order. They are found sample by sample, not kind by
    /// kind, so the roots stay ordered by u.
    void examine_sample(std::size_t sample_index) {
        if (!is_defined(sample_index)) return;
        add_domain_edge_meetings(sample_index);
        if (m_differences[sample_index] == 0.0) {
            add_exact_zero(sample_index);
            return;
        }
        if (has_sign_change_after(sample_index)) {
            add_crossing_after(sample_index);
            return;
        }
        if (is_tangent_candidate(sample_index)) add_tangent_point(sample_index);
    }

    [[nodiscard]] bool is_defined(std::size_t sample_index) const {
        return std::isfinite(m_differences[sample_index]);
    }

    /// Where a domain starts or ends, the curves may meet on its edge.
    void add_domain_edge_meetings(std::size_t sample_index) {
        if (sample_index > 0 && !is_defined(sample_index - 1)) {
            if (const auto u = refine_domain_edge(m_grid.u(sample_index - 1),
                                                  m_grid.u(sample_index), m_first, m_second))
                add_root(*u);
        }
        if (sample_index + 1 < m_sample_count && !is_defined(sample_index + 1)) {
            if (const auto u = refine_domain_edge(m_grid.u(sample_index + 1),
                                                  m_grid.u(sample_index), m_first, m_second))
                add_root(*u);
        }
    }

    /// An exact zero at a sample: a root, unless the curves coincide around
    /// it (then no point is isolated).
    void add_exact_zero(std::size_t sample_index) {
        const bool is_zero_before = sample_index > 0 && m_differences[sample_index - 1] == 0.0;
        const bool is_zero_after =
            sample_index + 1 < m_sample_count && m_differences[sample_index + 1] == 0.0;
        if (!is_zero_before && !is_zero_after) add_root(m_grid.u(sample_index));
    }

    [[nodiscard]] bool has_sign_change_after(std::size_t sample_index) const {
        return sample_index + 1 < m_sample_count && is_defined(sample_index + 1) &&
               m_differences[sample_index + 1] != 0.0 &&
               have_opposite_signs(m_differences[sample_index], m_differences[sample_index + 1]);
    }

    void add_crossing_after(std::size_t sample_index) {
        if (const auto u = refine_crossing(m_grid.u(sample_index), m_grid.u(sample_index + 1),
                                           m_differences[sample_index], m_first, m_second))
            add_root(*u);
    }

    /// |f − g| has a local minimum at sample @p sample_index without changing sign,
    /// and it is small compared to how fast f changes.
    [[nodiscard]] bool is_tangent_candidate(std::size_t sample_index) const {
        if (sample_index == 0 || sample_index + 1 >= m_sample_count ||
            !is_defined(sample_index - 1) || !is_defined(sample_index + 1))
            return false;
        const double before = m_differences[sample_index - 1],
                     current = m_differences[sample_index], after = m_differences[sample_index + 1];
        const double distance = std::abs(current);
        if (distance > std::abs(before) || distance > std::abs(after)) return false;
        if (have_opposite_signs(before, current) || have_opposite_signs(after, current))
            return false;
        const double slope = std::max(std::abs(after - current), std::abs(current - before));
        const double scale = std::max({std::abs(m_first_samples[sample_index]),
                                       std::abs(m_second_samples[sample_index]), 1.0});
        return distance <= std::max(slope, tangent_candidate * scale * m_grid.step);
    }

    void add_tangent_point(std::size_t sample_index) {
        if (const auto u = refine_tangent(m_grid.u(sample_index - 1), m_grid.u(sample_index + 1),
                                          m_first, m_second))
            add_root(*u);
    }

    void add_root(double u) {
        // The same point can be found from two neighbouring intervals.
        if (m_roots.empty() || u - m_roots.back() > m_grid.step / 2.0) m_roots.push_back(u);
    }

    const SampleGrid& m_grid;
    std::span<const double> m_first_samples;
    std::span<const double> m_second_samples;
    const Function& m_first;
    const Function& m_second;
    std::size_t m_sample_count;
    std::vector<double> m_differences;  ///< f − g at every sample
    std::vector<double> m_roots;        ///< u of the points found, ascending
};

}  // namespace

std::vector<Vec2d> find_intersections(const SampleGrid& grid, std::span<const double> first_samples,
                                      std::span<const double> second_samples, const Function& first,
                                      const Function& second, std::size_t limit) {
    IntersectionSearch search(grid, first_samples, second_samples, first, second);
    search.find_roots(limit);
    return search.points();
}

namespace {

/// Where f − g becomes defined between @p outside (undefined) and @p inside
/// (defined) — the edge of a domain, like x = 0 for sqrt(x) — if the curves
/// meet exactly there. Such a point is no sign change, so the crossing
/// search cannot see it.
std::optional<double> refine_domain_edge(double outside, double inside, const Function& first,
                                         const Function& second) {
    for (int i = 0; i < bisection_steps; ++i) {
        const double middle = outside + (inside - outside) / 2.0;
        if (middle == outside || middle == inside) break;
        if (std::isfinite(first(middle) - second(middle))) {
            inside = middle;
        } else {
            outside = middle;
        }
    }
    const double first_at_edge = first(inside), second_at_edge = second(inside);
    if (!is_zero(first_at_edge - second_at_edge, first_at_edge, second_at_edge))
        return std::nullopt;
    return inside;
}

bool have_opposite_signs(double first, double second) {
    return (first < 0.0) != (second < 0.0);
}

/// The crossing inside [left, right], given f − g of opposite signs at the endpoints, if
/// it is a true root of f − g and not a jump.
std::optional<double> refine_crossing(double left, double right, double difference_at_left,
                                      const Function& first, const Function& second) {
    for (int i = 0; i < bisection_steps && left < right; ++i) {
        const double middle = left + (right - left) / 2.0;
        if (middle <= left || middle >= right) break;  // adjacent doubles
        const double difference_at_middle = first(middle) - second(middle);
        if (!std::isfinite(difference_at_middle))
            return std::nullopt;  // undefined inside: a gap, not a crossing
        if (difference_at_middle == 0.0) return middle;
        if (!have_opposite_signs(difference_at_middle, difference_at_left)) {
            left = middle;
            difference_at_left = difference_at_middle;
        } else {
            right = middle;
        }
    }
    // Pick the end with the smaller |f − g| and check it really is a root:
    // across a jump |f − g| stays large however small the interval gets.
    const double first_at_left = first(left), second_at_left = second(left),
                 first_at_right = first(right), second_at_right = second(right);
    const double root =
        std::abs(first_at_left - second_at_left) <= std::abs(first_at_right - second_at_right)
            ? left
            : right;
    const double first_at_root = first(root), second_at_root = second(root);
    if (!is_zero(first_at_root - second_at_root, first_at_root, second_at_root) &&
        !is_zero(first_at_left - second_at_left, first_at_left, second_at_left) &&
        !is_zero(first_at_right - second_at_right, first_at_right, second_at_right)) {
        return std::nullopt;
    }
    return root;
}

/// The point of [left, right] where |f − g| is smallest, if f − g reaches zero
/// there. Golden-section search.
std::optional<double> refine_tangent(double left, double right, const Function& first,
                                     const Function& second) {
    const auto distance_at = [&](double root) {
        const double difference = first(root) - second(root);
        return std::isfinite(difference) ? std::abs(difference) : HUGE_VAL;
    };
    double lower = right - inverse_golden_ratio * (right - left);
    double upper = left + inverse_golden_ratio * (right - left);
    double distance_at_lower = distance_at(lower), distance_at_upper = distance_at(upper);
    for (int i = 0; i < golden_steps && right - left > 0.0; ++i) {
        if (distance_at_lower < distance_at_upper) {
            right = upper;
            upper = lower;
            distance_at_upper = distance_at_lower;
            lower = right - inverse_golden_ratio * (right - left);
            distance_at_lower = distance_at(lower);
        } else {
            left = lower;
            lower = upper;
            distance_at_lower = distance_at_upper;
            upper = left + inverse_golden_ratio * (right - left);
            distance_at_upper = distance_at(upper);
        }
    }
    const double root = distance_at_lower < distance_at_upper ? lower : upper;
    const double first_at_root = first(root), second_at_root = second(root);
    // A tangent's |f − g| falls quadratically, so the search lands at about
    // √ε relative error in u and ε in the difference.
    if (!std::isfinite(first_at_root) || !std::isfinite(second_at_root) ||
        !is_zero(first_at_root - second_at_root, first_at_root, second_at_root))
        return std::nullopt;
    return root;
}

bool is_zero(double difference, double first_value, double second_value) {
    return std::abs(difference) <=
           relative_tolerance * std::max({1.0, std::abs(first_value), std::abs(second_value)});
}

}  // namespace

}  // namespace gc::plot
