#include "plot/view/Viewport.hpp"

#include <algorithm>
#include <cmath>

namespace gc::plot {
namespace {

constexpr double min_scale = 1e-6;
constexpr double max_scale = 1e9;

/// Speed of the zoom animation: larger values catch up faster.
constexpr double zoom_smoothing = 14.0;

/// The animation stops when both scales are within this log-ratio of the target.
constexpr double zoom_tolerance = 1e-4;

Vec2d clamp_scale(Vec2d scale);
sf::Vector2<double> center_of(const sf::FloatRect& canvas);
bool is_valid_factor(double factor);
Vec2d multiply(Vec2d first, Vec2d second);

}  // namespace

void Viewport::set_pixel_scale(double pixel_scale) {
    const double factor = default_logical_scale * pixel_scale / m_default_scale;
    m_default_scale *= factor;
    m_scale = clamp_scale(m_scale * factor);
    m_target_scale = clamp_scale(m_target_scale * factor);
    m_zoom_anchor *= static_cast<float>(factor);
}

void Viewport::set_canvas(const sf::FloatRect& canvas, const sf::FloatRect& focus, Keep keep) {
    if (keep == Keep::ScreenPositions && m_focus.size.x > 0.0f && m_focus.size.y > 0.0f) {
        // Keep the screen position of every world point: the anchor moved
        // by `focus_shift` pixels, so the world point at the anchor moves along.
        const Vec2d focus_shift = center_of(focus) - center_of(m_focus);
        m_center.x += focus_shift.x / m_scale.x;
        m_center.y -= focus_shift.y / m_scale.y;
    }
    m_canvas = canvas;
    m_focus = focus;
}

double Viewport::to_screen_x(double world_x) const {
    return center_of(m_focus).x + (world_x - m_center.x) * m_scale.x;
}

double Viewport::to_screen_y(double world_y) const {
    return center_of(m_focus).y - (world_y - m_center.y) * m_scale.y;
}

sf::Vector2f Viewport::to_screen(Vec2d world) const {
    return {static_cast<float>(to_screen_x(world.x)), static_cast<float>(to_screen_y(world.y))};
}

double Viewport::to_world_x(double screen_x) const {
    return m_center.x + (screen_x - center_of(m_focus).x) / m_scale.x;
}

double Viewport::to_world_y(double screen_y) const {
    return m_center.y - (screen_y - center_of(m_focus).y) / m_scale.y;
}

Vec2d Viewport::to_world(sf::Vector2f screen) const {
    return {to_world_x(screen.x), to_world_y(screen.y)};
}

WorldBounds Viewport::visible_bounds() const {
    const double left = m_canvas.position.x;
    const double top = m_canvas.position.y;
    return {
        .left = to_world_x(left),
        .right = to_world_x(left + m_canvas.size.x),
        .bottom = to_world_y(top + m_canvas.size.y),
        .top = to_world_y(top),
    };
}

void Viewport::pan(sf::Vector2f pixel_delta) {
    m_center.x -= pixel_delta.x / m_scale.x;
    m_center.y += pixel_delta.y / m_scale.y;
}

void Viewport::zoom(sf::Vector2f screen_anchor, Vec2d factors) {
    if (!is_valid_factor(factors.x) || !is_valid_factor(factors.y)) return;
    m_zoom_anchor = screen_anchor;
    m_target_scale = clamp_scale(multiply(m_target_scale, factors));
}

void Viewport::zoom_immediately(sf::Vector2f screen_anchor, Vec2d factors) {
    if (!is_valid_factor(factors.x) || !is_valid_factor(factors.y)) return;
    // Keep any animation already in progress: its remaining part is preserved.
    const Vec2d remaining_zoom{m_target_scale.x / m_scale.x, m_target_scale.y / m_scale.y};
    set_scale_around(clamp_scale(multiply(m_scale, factors)), screen_anchor);
    m_target_scale = clamp_scale(multiply(m_scale, remaining_zoom));
}

sf::Vector2f Viewport::focus_center() const {
    const auto center = center_of(m_focus);
    return {static_cast<float>(center.x), static_cast<float>(center.y)};
}

void Viewport::update(double elapsed_seconds) {
    const Vec2d remaining_log_zoom{std::log(m_target_scale.x / m_scale.x),
                                   std::log(m_target_scale.y / m_scale.y)};
    if (std::abs(remaining_log_zoom.x) < zoom_tolerance &&
        std::abs(remaining_log_zoom.y) < zoom_tolerance) {
        set_scale_around(m_target_scale, m_zoom_anchor);
        return;
    }

    // Exponential approach in log-space, per axis: frame-rate independent
    // and smooth, and the ratio between the axes changes evenly too.
    const double zoom_fraction = 1.0 - std::exp(-zoom_smoothing * elapsed_seconds);
    set_scale_around({m_scale.x * std::exp(remaining_log_zoom.x * zoom_fraction),
                      m_scale.y * std::exp(remaining_log_zoom.y * zoom_fraction)},
                     m_zoom_anchor);
}

void Viewport::reset() {
    m_center = {0.0, 0.0};
    m_scale = {m_default_scale, m_default_scale};
    m_target_scale = m_scale;
}

void Viewport::set_scale_around(Vec2d scale, sf::Vector2f anchor) {
    const Vec2d anchor_before = to_world(anchor);
    m_scale = scale;
    const Vec2d anchor_after = to_world(anchor);
    m_center += anchor_before - anchor_after;
}

namespace {

Vec2d clamp_scale(Vec2d scale) {
    return {std::clamp(scale.x, min_scale, max_scale), std::clamp(scale.y, min_scale, max_scale)};
}

sf::Vector2<double> center_of(const sf::FloatRect& canvas) {
    return {canvas.position.x + canvas.size.x / 2.0, canvas.position.y + canvas.size.y / 2.0};
}

bool is_valid_factor(double factor) {
    return factor > 0.0 && std::isfinite(factor);
}

Vec2d multiply(Vec2d first, Vec2d second) {
    return {first.x * second.x, first.y * second.y};
}

}  // namespace

}  // namespace gc::plot
