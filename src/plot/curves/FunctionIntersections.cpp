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

bool isZero(double difference, double fValue, double gValue) {
    return std::abs(difference) <= kRelativeTolerance * std::max({1.0, std::abs(fValue), std::abs(gValue)});
}

bool haveOppositeSigns(double first, double second) { return (first < 0.0) != (second < 0.0); }

/// The crossing inside [a, b], given f − g at a and b of opposite signs, if
/// it is a true root of f − g and not a jump.
std::optional<double> refineCrossing(double a, double b, double differenceAtA, const Function& f, const Function& g) {
    for (int i = 0; i < kBisectionSteps && a < b; ++i) {
        const double mid = a + (b - a) / 2.0;
        if (mid <= a || mid >= b) break;  // adjacent doubles
        const double differenceAtMid = f(mid) - g(mid);
        if (!std::isfinite(differenceAtMid)) return std::nullopt;  // undefined inside: a gap, not a crossing
        if (differenceAtMid == 0.0) return mid;
        if (!haveOppositeSigns(differenceAtMid, differenceAtA)) {
            a = mid;
            differenceAtA = differenceAtMid;
        } else {
            b = mid;
        }
    }
    // Pick the end with the smaller |f − g| and check it really is a root:
    // across a jump |f − g| stays large however small the interval gets.
    const double fAtA = f(a), gAtA = g(a), fAtB = f(b), gAtB = g(b);
    const double u = std::abs(fAtA - gAtA) <= std::abs(fAtB - gAtB) ? a : b;
    const double fAtU = f(u), gAtU = g(u);
    if (!isZero(fAtU - gAtU, fAtU, gAtU) && !isZero(fAtA - gAtA, fAtA, gAtA) && !isZero(fAtB - gAtB, fAtB, gAtB)) {
        return std::nullopt;
    }
    return u;
}

/// Where f − g becomes defined between @p outside (undefined) and @p inside
/// (defined) — the edge of a domain, like x = 0 for sqrt(x) — if the curves
/// meet exactly there. Such a point is no sign change, so the crossing
/// search cannot see it.
std::optional<double> refineDomainEdge(double outside, double inside, const Function& f, const Function& g) {
    for (int i = 0; i < kBisectionSteps; ++i) {
        const double mid = outside + (inside - outside) / 2.0;
        if (mid == outside || mid == inside) break;
        if (std::isfinite(f(mid) - g(mid))) {
            inside = mid;
        } else {
            outside = mid;
        }
    }
    const double fAtEdge = f(inside), gAtEdge = g(inside);
    if (!isZero(fAtEdge - gAtEdge, fAtEdge, gAtEdge)) return std::nullopt;
    return inside;
}

/// The point of [a, b] where |f − g| is smallest, if f − g reaches zero
/// there. Golden-section search.
std::optional<double> refineTangent(double a, double b, const Function& f, const Function& g) {
    const auto distanceAt = [&](double u) {
        const double difference = f(u) - g(u);
        return std::isfinite(difference) ? std::abs(difference) : HUGE_VAL;
    };
    double lower = b - kInverseGoldenRatio * (b - a);
    double upper = a + kInverseGoldenRatio * (b - a);
    double distanceAtLower = distanceAt(lower), distanceAtUpper = distanceAt(upper);
    for (int i = 0; i < kGoldenSteps && b - a > 0.0; ++i) {
        if (distanceAtLower < distanceAtUpper) {
            b = upper;
            upper = lower;
            distanceAtUpper = distanceAtLower;
            lower = b - kInverseGoldenRatio * (b - a);
            distanceAtLower = distanceAt(lower);
        } else {
            a = lower;
            lower = upper;
            distanceAtLower = distanceAtUpper;
            upper = a + kInverseGoldenRatio * (b - a);
            distanceAtUpper = distanceAt(upper);
        }
    }
    const double u = distanceAtLower < distanceAtUpper ? lower : upper;
    const double fAtU = f(u), gAtU = g(u);
    // A tangent's |f − g| falls quadratically, so the search lands at about
    // √ε relative error in u and ε in the difference.
    if (!std::isfinite(fAtU) || !std::isfinite(gAtU) || !isZero(fAtU - gAtU, fAtU, gAtU)) return std::nullopt;
    return u;
}

/// One scan of the samples for the points where f and g meet.
class IntersectionSearch {
public:
    IntersectionSearch(const SampleGrid& grid, std::span<const double> fSamples, std::span<const double> gSamples,
                       const Function& f, const Function& g)
        : m_grid(grid),
          m_fSamples(fSamples),
          m_gSamples(gSamples),
          m_f(f),
          m_g(g),
          m_count(std::min({grid.count, fSamples.size(), gSamples.size()})),
          m_differences(m_count) {
        for (std::size_t n = 0; n < m_count; ++n) m_differences[n] = fSamples[n] - gSamples[n];
    }

    /// Looks at every sample in order, until @p limit points are found.
    void run(std::size_t limit) {
        for (std::size_t n = 0; n < m_count && m_roots.size() < limit; ++n) examineSample(n);
    }

    /// The points found, ordered by u; those where f is undefined dropped.
    [[nodiscard]] std::vector<Vec2d> points() const {
        std::vector<Vec2d> result;
        result.reserve(m_roots.size());
        for (const double u : m_roots) {
            const double v = m_f(u);
            if (std::isfinite(v)) result.push_back({u, v});
        }
        return result;
    }

private:
    /// The kinds of meeting points, looked for at sample @p n and up to the
    /// next, in this order. They are found sample by sample, not kind by
    /// kind, so the roots stay ordered by u.
    void examineSample(std::size_t n) {
        if (!isDefined(n)) return;
        addDomainEdgeMeetings(n);
        if (m_differences[n] == 0.0) {
            addExactZero(n);
            return;
        }
        if (hasSignChangeAfter(n)) {
            addCrossingAfter(n);
            return;
        }
        if (isTangentCandidate(n)) addTangentPoint(n);
    }

    [[nodiscard]] bool isDefined(std::size_t n) const { return std::isfinite(m_differences[n]); }

    void add(double u) {
        // The same point can be found from two neighbouring intervals.
        if (m_roots.empty() || u - m_roots.back() > m_grid.step / 2.0) m_roots.push_back(u);
    }

    /// Where a domain starts or ends, the curves may meet on its edge.
    void addDomainEdgeMeetings(std::size_t n) {
        if (n > 0 && !isDefined(n - 1)) {
            if (const auto u = refineDomainEdge(m_grid.u(n - 1), m_grid.u(n), m_f, m_g)) add(*u);
        }
        if (n + 1 < m_count && !isDefined(n + 1)) {
            if (const auto u = refineDomainEdge(m_grid.u(n + 1), m_grid.u(n), m_f, m_g)) add(*u);
        }
    }

    /// An exact zero at a sample: a root, unless the curves coincide around
    /// it (then no point is isolated).
    void addExactZero(std::size_t n) {
        const bool zeroBefore = n > 0 && m_differences[n - 1] == 0.0;
        const bool zeroAfter = n + 1 < m_count && m_differences[n + 1] == 0.0;
        if (!zeroBefore && !zeroAfter) add(m_grid.u(n));
    }

    [[nodiscard]] bool hasSignChangeAfter(std::size_t n) const {
        return n + 1 < m_count && isDefined(n + 1) && m_differences[n + 1] != 0.0 &&
               haveOppositeSigns(m_differences[n], m_differences[n + 1]);
    }

    void addCrossingAfter(std::size_t n) {
        if (const auto u = refineCrossing(m_grid.u(n), m_grid.u(n + 1), m_differences[n], m_f, m_g)) add(*u);
    }

    /// |f − g| has a local minimum at sample @p n without changing sign,
    /// and it is small compared to how fast f changes.
    [[nodiscard]] bool isTangentCandidate(std::size_t n) const {
        if (n == 0 || n + 1 >= m_count || !isDefined(n - 1) || !isDefined(n + 1)) return false;
        const double before = m_differences[n - 1], here = m_differences[n], after = m_differences[n + 1];
        const double distance = std::abs(here);
        if (distance > std::abs(before) || distance > std::abs(after)) return false;
        if (haveOppositeSigns(before, here) || haveOppositeSigns(after, here)) return false;
        const double slope = std::max(std::abs(after - here), std::abs(here - before));
        const double scale = std::max({std::abs(m_fSamples[n]), std::abs(m_gSamples[n]), 1.0});
        return distance <= std::max(slope, kTangentCandidate * scale * m_grid.step);
    }

    void addTangentPoint(std::size_t n) {
        if (const auto u = refineTangent(m_grid.u(n - 1), m_grid.u(n + 1), m_f, m_g)) add(*u);
    }

    const SampleGrid& m_grid;
    std::span<const double> m_fSamples;
    std::span<const double> m_gSamples;
    const Function& m_f;
    const Function& m_g;
    std::size_t m_count;
    std::vector<double> m_differences;  ///< f − g at every sample
    std::vector<double> m_roots;        ///< u of the points found, ascending
};

}  // namespace

std::vector<Vec2d> findIntersections(const SampleGrid& grid, std::span<const double> fSamples,
                                     std::span<const double> gSamples, const Function& f, const Function& g,
                                     std::size_t limit) {
    IntersectionSearch search(grid, fSamples, gSamples, f, g);
    search.run(limit);
    return search.points();
}

}  // namespace gc::plot
