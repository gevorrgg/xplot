#include "plot/view/AnimatedBasis.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace gc::plot {
namespace {

/// Following stops once the basis is this close to the target, relative to
/// the vectors' length: far below a pixel at any zoom that shows them.
constexpr double follow_epsilon = 1e-9;

Vec2d interpolate_linearly(Vec2d from, Vec2d to, double progress);
bool is_close(const Basis& first, const Basis& second);
double ease_in_out(double progress);

}  // namespace

void AnimatedBasis::jump_to(const Basis& basis) {
    m_start = basis;
    m_current = basis;
    m_target = basis;
    m_progress = 1.0;
    m_motion = Motion::Interpolate;
}

void AnimatedBasis::follow(const Basis& basis) {
    m_target = basis;
    m_motion = Motion::Follow;
}

void AnimatedBasis::rotate_by(double radians) {
    if (radians == 0.0 || !std::isfinite(radians)) return;
    jump_to(m_target);  // finish what was in progress
    m_angle = radians;
    m_target = m_start.rotated(radians);
    m_progress = 0.0;
    // Longer turns take a little longer: a quarter turn the usual time,
    // a full turn 0.9 s (time grows with the square root), at most 1.5 s.
    m_duration =
        std::min(1.5, duration_seconds *
                          std::max(1.0, std::sqrt(std::abs(radians) / (std::numbers::pi / 2.0))));
    m_motion = Motion::Rotate;
}

void AnimatedBasis::animate_to(const Basis& basis) {
    if (basis == m_target) return;
    if (!Basis::interpolate(m_current, basis, 0.5)) {
        jump_to(basis);  // no valid path (extremely flat bases): jump
        return;
    }
    m_start = m_current;
    m_target = basis;
    m_progress = 0.0;
    m_duration = duration_seconds;
    m_motion = Motion::Interpolate;
}

void AnimatedBasis::update(double elapsed_seconds) {
    if (!is_animating()) return;

    if (m_motion == Motion::Follow) {
        // Exponential approach: frame-rate independent, since covering
        // 1 − e^(−dt/τ) of the distance per frame compounds to the same
        // curve however the time is sliced. The vectors are blended
        // linearly — while one vector is dragged the other stays exactly
        // put — and if a blend would be degenerate the target is taken.
        const double follow_fraction =
            1.0 - std::exp(-std::max(0.0, elapsed_seconds) / follow_seconds);
        const auto next_basis =
            Basis::make(interpolate_linearly(m_current.i(), m_target.i(), follow_fraction),
                        interpolate_linearly(m_current.j(), m_target.j(), follow_fraction));
        if (next_basis && !is_close(*next_basis, m_target)) {
            m_current = *next_basis;
        } else {
            jump_to(m_target);
        }
        return;
    }

    m_progress = std::min(1.0, m_progress + elapsed_seconds / m_duration);
    if (m_motion == Motion::Rotate) {
        // At progress 1 this is exactly m_target (same computation).
        m_current = m_start.rotated(m_angle * ease_in_out(m_progress));
        if (m_progress >= 1.0) jump_to(m_target);
        return;
    }
    if (const auto next_basis = Basis::interpolate(m_start, m_target, ease_in_out(m_progress))) {
        m_current = *next_basis;
    } else {
        jump_to(m_target);  // the path left the valid region: finish at once
    }
}

namespace {

Vec2d interpolate_linearly(Vec2d from, Vec2d to, double progress) {
    return from + (to - from) * progress;
}

bool is_close(const Basis& first, const Basis& second) {
    const double scale = std::max({1e-12, first.i().length(), first.j().length()});
    return (first.i() - second.i()).length() <= follow_epsilon * scale &&
           (first.j() - second.j()).length() <= follow_epsilon * scale;
}

/// Smoothstep easing: starts and ends with zero velocity.
double ease_in_out(double progress) {
    return progress * progress * (3.0 - 2.0 * progress);
}

}  // namespace

}  // namespace gc::plot
