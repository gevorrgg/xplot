#include "plot/Intersections.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace gc::plot {
namespace {

/// Bisection steps: each halves the interval, so 64 reach the spacing of
/// doubles from any starting interval.
constexpr int kBisectionSteps = 64;
constexpr int kGoldenSteps = 80;

/// d is "zero" when it is this small relative to the values compared: the
/// remaining difference is rounding error.
constexpr double kRelativeTolerance = 1e-9;

/// A tangent point is looked for only where |d| at a sample is within this
/// many samples' worth of v-change of zero; elsewhere the curves are
/// clearly apart.
constexpr double kTangentCandidate = 0.02;

bool isZero(double d, double f, double g) {
    return std::abs(d) <= kRelativeTolerance * std::max({1.0, std::abs(f), std::abs(g)});
}

/// The crossing inside [a, b], given d(a) and d(b) of opposite signs, if it
/// is a true root of d and not a jump.
std::optional<double> refineCrossing(double a, double b, double da,
                                     const std::function<double(double)>& f,
                                     const std::function<double(double)>& g) {
    for (int i = 0; i < kBisectionSteps && a < b; ++i) {
        const double mid = a + (b - a) / 2.0;
        if (mid <= a || mid >= b) break;  // adjacent doubles
        const double dm = f(mid) - g(mid);
        if (!std::isfinite(dm)) return std::nullopt;  // undefined inside: a gap, not a crossing
        if (dm == 0.0) return mid;
        if ((dm < 0.0) == (da < 0.0)) {
            a = mid;
            da = dm;
        } else {
            b = mid;
        }
    }
    // Pick the end with the smaller |d| and check it really is a root:
    // across a jump |d| stays large however small the interval gets.
    const double fa = f(a), ga = g(a), fb = f(b), gb = g(b);
    const double u = std::abs(fa - ga) <= std::abs(fb - gb) ? a : b;
    const double fu = f(u), gu = g(u);
    if (!isZero(fu - gu, fu, gu) && !isZero(fa - ga, fa, ga) && !isZero(fb - gb, fb, gb)) {
        return std::nullopt;
    }
    return u;
}

/// Where f − g becomes defined between @p outside (undefined) and @p inside
/// (defined) — the edge of a domain, like x = 0 for sqrt(x) — if the curves
/// meet exactly there. Such a point is no sign change, so the crossing
/// search cannot see it.
std::optional<double> refineDomainEdge(double outside, double inside,
                                       const std::function<double(double)>& f,
                                       const std::function<double(double)>& g) {
    for (int i = 0; i < kBisectionSteps; ++i) {
        const double mid = outside + (inside - outside) / 2.0;
        if (mid == outside || mid == inside) break;
        if (std::isfinite(f(mid) - g(mid))) {
            inside = mid;
        } else {
            outside = mid;
        }
    }
    const double fu = f(inside), gu = g(inside);
    if (!isZero(fu - gu, fu, gu)) return std::nullopt;
    return inside;
}

/// The point of [a, b] where |d| is smallest, if d reaches zero there.
std::optional<double> refineTangent(double a, double b, const std::function<double(double)>& f,
                                    const std::function<double(double)>& g) {
    constexpr double kInvPhi = 0.6180339887498949;
    const auto absD = [&](double u) {
        const double d = f(u) - g(u);
        return std::isfinite(d) ? std::abs(d) : HUGE_VAL;
    };
    double c = b - kInvPhi * (b - a);
    double d = a + kInvPhi * (b - a);
    double fc = absD(c), fd = absD(d);
    for (int i = 0; i < kGoldenSteps && b - a > 0.0; ++i) {
        if (fc < fd) {
            b = d;
            d = c;
            fd = fc;
            c = b - kInvPhi * (b - a);
            fc = absD(c);
        } else {
            a = c;
            c = d;
            fc = fd;
            d = a + kInvPhi * (b - a);
            fd = absD(d);
        }
    }
    const double u = fc < fd ? c : d;
    const double fu = f(u), gu = g(u);
    // A tangent's |d| falls quadratically, so the search lands at about
    // √ε relative error in u and ε in d.
    if (!std::isfinite(fu) || !std::isfinite(gu) || !isZero(fu - gu, fu, gu)) return std::nullopt;
    return u;
}

}  // namespace

std::vector<Vec2d> findIntersections(const SampleGrid& grid, std::span<const double> fSamples,
                                     std::span<const double> gSamples,
                                     const std::function<double(double)>& f,
                                     const std::function<double(double)>& g, std::size_t limit) {
    const std::size_t count = std::min({grid.count, fSamples.size(), gSamples.size()});
    std::vector<double> d(count);
    for (std::size_t n = 0; n < count; ++n) d[n] = fSamples[n] - gSamples[n];
    const auto defined = [&](std::size_t n) { return std::isfinite(d[n]); };

    std::vector<double> roots;
    const auto add = [&](double u) {
        // The same point can be found from two neighbouring intervals.
        if (roots.empty() || u - roots.back() > grid.step / 2.0) roots.push_back(u);
    };

    for (std::size_t n = 0; n < count && roots.size() < limit; ++n) {
        if (!defined(n)) continue;

        // Where a domain starts or ends, the curves may meet on its edge.
        if (n > 0 && !defined(n - 1)) {
            if (const auto u = refineDomainEdge(grid.u(n - 1), grid.u(n), f, g)) add(*u);
        }
        if (n + 1 < count && !defined(n + 1)) {
            if (const auto u = refineDomainEdge(grid.u(n + 1), grid.u(n), f, g)) add(*u);
        }

        // An exact zero at a sample: a root, unless the curves coincide
        // around it (then no point is isolated).
        if (d[n] == 0.0) {
            const bool zeroBefore = n > 0 && d[n - 1] == 0.0;
            const bool zeroAfter = n + 1 < count && d[n + 1] == 0.0;
            if (!zeroBefore && !zeroAfter) add(grid.u(n));
            continue;
        }

        if (n + 1 < count && defined(n + 1) && d[n + 1] != 0.0 && (d[n] < 0.0) != (d[n + 1] < 0.0)) {
            if (const auto u = refineCrossing(grid.u(n), grid.u(n + 1), d[n], f, g)) add(*u);
            continue;
        }

        // Tangent candidate: |d| has a local minimum here without changing
        // sign, and it is small compared to how fast f changes.
        if (n == 0 || n + 1 >= count || !defined(n - 1) || !defined(n + 1)) continue;
        const double here = std::abs(d[n]);
        if (here > std::abs(d[n - 1]) || here > std::abs(d[n + 1])) continue;
        if ((d[n - 1] < 0.0) != (d[n] < 0.0) || (d[n + 1] < 0.0) != (d[n] < 0.0)) continue;
        const double slope = std::max(std::abs(d[n + 1] - d[n]), std::abs(d[n] - d[n - 1]));
        const double scale = std::max({std::abs(fSamples[n]), std::abs(gSamples[n]), 1.0});
        if (here > std::max(slope, kTangentCandidate * scale * grid.step)) continue;
        if (const auto u = refineTangent(grid.u(n - 1), grid.u(n + 1), f, g)) add(*u);
    }

    std::vector<Vec2d> points;
    points.reserve(roots.size());
    for (const double u : roots) {
        const double v = f(u);
        if (std::isfinite(v)) points.push_back({u, v});
    }
    return points;
}

}  // namespace gc::plot
