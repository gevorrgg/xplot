#include "plot/AnimatedBasis.hpp"

#include <algorithm>
#include <cmath>

namespace gc::plot {
namespace {

/// Smoothstep easing: starts and ends with zero velocity.
double ease(double t) { return t * t * (3.0 - 2.0 * t); }

/// Following stops once the basis is this close to the target, relative to
/// the vectors' length: far below a pixel at any zoom that shows them.
constexpr double kFollowEpsilon = 1e-9;

Vec2d lerp(Vec2d from, Vec2d to, double t) { return from + (to - from) * t; }

bool isClose(const Basis& a, const Basis& b) {
    const double scale = std::max({1e-12, a.i().length(), a.j().length()});
    return (a.i() - b.i()).length() <= kFollowEpsilon * scale &&
           (a.j() - b.j()).length() <= kFollowEpsilon * scale;
}

}  // namespace

void AnimatedBasis::set(const Basis& basis) {
    m_start = basis;
    m_current = basis;
    m_target = basis;
    m_progress = 1.0;
    m_following = false;
}

void AnimatedBasis::follow(const Basis& basis) {
    m_target = basis;
    m_following = true;
}

void AnimatedBasis::animateTo(const Basis& basis) {
    if (basis == m_target) return;
    if (!Basis::interpolate(m_current, basis, 0.5)) {
        set(basis);  // no valid path (extremely flat bases): jump
        return;
    }
    m_start = m_current;
    m_target = basis;
    m_progress = 0.0;
    m_following = false;
}

void AnimatedBasis::update(double dtSeconds) {
    if (!isAnimating()) return;

    if (m_following) {
        // Exponential approach: frame-rate independent, since covering
        // 1 − e^(−dt/τ) of the distance per frame compounds to the same
        // curve however the time is sliced. The vectors are blended
        // linearly — while one vector is dragged the other stays exactly
        // put — and if a blend would be degenerate the target is taken.
        const double t = 1.0 - std::exp(-std::max(0.0, dtSeconds) / kFollowSeconds);
        const auto next = Basis::make(lerp(m_current.i(), m_target.i(), t),
                                      lerp(m_current.j(), m_target.j(), t));
        if (next && !isClose(*next, m_target)) {
            m_current = *next;
        } else {
            set(m_target);
        }
        return;
    }

    m_progress = std::min(1.0, m_progress + dtSeconds / kDurationSeconds);
    if (const auto next = Basis::interpolate(m_start, m_target, ease(m_progress))) {
        m_current = *next;
    } else {
        set(m_target);  // the path left the valid region: finish at once
    }
}

}  // namespace gc::plot
