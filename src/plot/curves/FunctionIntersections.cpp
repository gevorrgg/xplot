#include "plot/curves/FunctionIntersections.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace gc::plot {
namespace {

using Function = std::function<double(double)>;

/// Bisection steps: each halves the interval, so 64 reach the spacing of
/// doubles from any starting interval.
constexpr int kBisectionSteps = 64;
constexpr int kGoldenSteps = 80;

/// A difference is "zero" when it is this small relative to the values
/// compared: the remaining difference is rounding error.
constexpr double kRelativeTolerance = 1e-9;

/// A tangent point is looked for only where |f − g| at a sample is within
/// this many samples' worth of v-change of zero; elsewhere the curves are
/// clearly apart.
constexpr double kTangentCandidate = 0.02;

constexpr double kInverseGoldenRatio = 0.6180339887498949;

bool isZero(double difference, double first_value, double second_value) {
    return std::abs(difference) <=
           kRelativeTolerance * std::max({1.0, std::abs(first_value), std::abs(second_value)});
}

bool haveOppositeSigns(double first, double second) { return (first < 0.0) != (second < 0.0); }

/// The crossing inside [left, right], given f − g of opposite signs at the endpoints, if
/// it is a true root of f − g and not a jump.
std::optional<double> refineCrossing(double left, double right, double difference_at_left,
                                     const Function& first, const Function& second) {
    for (int i = 0; i < kBisectionSteps && left < right; ++i) {
        const double middle = left + (right - left) / 2.0;
        if (middle <= left || middle >= right) break;  // adjacent doubles
        const double difference_at_middle = first(middle) - second(middle);
        if (!std::isfinite(difference_at_middle))
            return std::nullopt;  // undefined inside: a gap, not a crossing
        if (difference_at_middle == 0.0) return middle;
        if (!haveOppositeSigns(difference_at_middle, difference_at_left)) {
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
    if (!isZero(first_at_root - second_at_root, first_at_root, second_at_root) &&
        !isZero(first_at_left - second_at_left, first_at_left, second_at_left) &&
        !isZero(first_at_right - second_at_right, first_at_right, second_at_right)) {
        return std::nullopt;
    }
    return root;
}

/// Where f − g becomes defined between @p outside (undefined) and @p inside
/// (defined) — the edge of a domain, like x = 0 for sqrt(x) — if the curves
/// meet exactly there. Such a point is no sign change, so the crossing
/// search cannot see it.
std::optional<double> refineDomainEdge(double outside, double inside, const Function& first,
                                       const Function& second) {
    for (int i = 0; i < kBisectionSteps; ++i) {
        const double middle = outside + (inside - outside) / 2.0;
        if (middle == outside || middle == inside) break;
        if (std::isfinite(first(middle) - second(middle))) {
            inside = middle;
        } else {
            outside = middle;
        }
    }
    const double first_at_edge = first(inside), second_at_edge = second(inside);
    if (!isZero(first_at_edge - second_at_edge, first_at_edge, second_at_edge)) return std::nullopt;
    return inside;
}

/// The point of [left, right] where |f − g| is smallest, if f − g reaches zero
/// there. Golden-section search.
std::optional<double> refineTangent(double left, double right, const Function& first,
                                    const Function& second) {
    const auto distanceAt = [&](double root) {
        const double difference = first(root) - second(root);
        return std::isfinite(difference) ? std::abs(difference) : HUGE_VAL;
    };
    double lower = right - kInverseGoldenRatio * (right - left);
    double upper = left + kInverseGoldenRatio * (right - left);
    double distanceAtLower = distanceAt(lower), distanceAtUpper = distanceAt(upper);
    for (int i = 0; i < kGoldenSteps && right - left > 0.0; ++i) {
        if (distanceAtLower < distanceAtUpper) {
            right = upper;
            upper = lower;
            distanceAtUpper = distanceAtLower;
            lower = right - kInverseGoldenRatio * (right - left);
            distanceAtLower = distanceAt(lower);
        } else {
            left = lower;
            lower = upper;
            distanceAtLower = distanceAtUpper;
            upper = left + kInverseGoldenRatio * (right - left);
            distanceAtUpper = distanceAt(upper);
        }
    }
    const double root = distanceAtLower < distanceAtUpper ? lower : upper;
    const double first_at_root = first(root), second_at_root = second(root);
    // A tangent's |f − g| falls quadratically, so the search lands at about
    // √ε relative error in u and ε in the difference.
    if (!std::isfinite(first_at_root) || !std::isfinite(second_at_root) ||
        !isZero(first_at_root - second_at_root, first_at_root, second_at_root))
        return std::nullopt;
    return root;
}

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
            examineSample(sample_index);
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
    void examineSample(std::size_t sample_index) {
        if (!isDefined(sample_index)) return;
        addDomainEdgeMeetings(sample_index);
        if (m_differences[sample_index] == 0.0) {
            addExactZero(sample_index);
            return;
        }
        if (hasSignChangeAfter(sample_index)) {
            addCrossingAfter(sample_index);
            return;
        }
        if (isTangentCandidate(sample_index)) addTangentPoint(sample_index);
    }

    [[nodiscard]] bool isDefined(std::size_t sample_index) const {
        return std::isfinite(m_differences[sample_index]);
    }

    void add_root(double u) {
        // The same point can be found from two neighbouring intervals.
        if (m_roots.empty() || u - m_roots.back() > m_grid.step / 2.0) m_roots.push_back(u);
    }

    /// Where a domain starts or ends, the curves may meet on its edge.
    void addDomainEdgeMeetings(std::size_t sample_index) {
        if (sample_index > 0 && !isDefined(sample_index - 1)) {
            if (const auto u = refineDomainEdge(m_grid.u(sample_index - 1), m_grid.u(sample_index),
                                                m_first, m_second))
                add_root(*u);
        }
        if (sample_index + 1 < m_sample_count && !isDefined(sample_index + 1)) {
            if (const auto u = refineDomainEdge(m_grid.u(sample_index + 1), m_grid.u(sample_index),
                                                m_first, m_second))
                add_root(*u);
        }
    }

    /// An exact zero at a sample: a root, unless the curves coincide around
    /// it (then no point is isolated).
    void addExactZero(std::size_t sample_index) {
        const bool is_zero_before = sample_index > 0 && m_differences[sample_index - 1] == 0.0;
        const bool is_zero_after =
            sample_index + 1 < m_sample_count && m_differences[sample_index + 1] == 0.0;
        if (!is_zero_before && !is_zero_after) add_root(m_grid.u(sample_index));
    }

    [[nodiscard]] bool hasSignChangeAfter(std::size_t sample_index) const {
        return sample_index + 1 < m_sample_count && isDefined(sample_index + 1) &&
               m_differences[sample_index + 1] != 0.0 &&
               haveOppositeSigns(m_differences[sample_index], m_differences[sample_index + 1]);
    }

    void addCrossingAfter(std::size_t sample_index) {
        if (const auto u = refineCrossing(m_grid.u(sample_index), m_grid.u(sample_index + 1),
                                          m_differences[sample_index], m_first, m_second))
            add_root(*u);
    }

    /// |f − g| has a local minimum at sample @p sample_index without changing sign,
    /// and it is small compared to how fast f changes.
    [[nodiscard]] bool isTangentCandidate(std::size_t sample_index) const {
        if (sample_index == 0 || sample_index + 1 >= m_sample_count ||
            !isDefined(sample_index - 1) || !isDefined(sample_index + 1))
            return false;
        const double before = m_differences[sample_index - 1],
                     current = m_differences[sample_index], after = m_differences[sample_index + 1];
        const double distance = std::abs(current);
        if (distance > std::abs(before) || distance > std::abs(after)) return false;
        if (haveOppositeSigns(before, current) || haveOppositeSigns(after, current)) return false;
        const double slope = std::max(std::abs(after - current), std::abs(current - before));
        const double scale = std::max({std::abs(m_first_samples[sample_index]),
                                       std::abs(m_second_samples[sample_index]), 1.0});
        return distance <= std::max(slope, kTangentCandidate * scale * m_grid.step);
    }

    void addTangentPoint(std::size_t sample_index) {
        if (const auto u = refineTangent(m_grid.u(sample_index - 1), m_grid.u(sample_index + 1),
                                         m_first, m_second))
            add_root(*u);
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

std::vector<Vec2d> findIntersections(const SampleGrid& grid, std::span<const double> first_samples,
                                     std::span<const double> second_samples, const Function& first,
                                     const Function& second, std::size_t limit) {
    IntersectionSearch search(grid, first_samples, second_samples, first, second);
    search.find_roots(limit);
    return search.points();
}

}  // namespace gc::plot
