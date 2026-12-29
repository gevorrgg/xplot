#include "plot/view/Viewport.hpp"

#include <algorithm>
#include <cmath>

namespace gc::plot {
namespace {

constexpr double kMinScale = 1e-6;
constexpr double kMaxScale = 1e9;

/// Speed of the zoom animation: larger values catch up faster.
constexpr double kZoomSmoothing = 14.0;

/// The animation stops when both scales are within this log-ratio of the target.
constexpr double kZoomTolerance = 1e-4;

sf::Vector2<double> centerOf(const sf::FloatRect& canvas) {
    return {canvas.position.x + canvas.size.x / 2.0, canvas.position.y + canvas.size.y / 2.0};
}

bool isValidFactor(double factor) { return factor > 0.0 && std::isfinite(factor); }

Vec2d clampScale(Vec2d scale) {
    return {std::clamp(scale.x, kMinScale, kMaxScale), std::clamp(scale.y, kMinScale, kMaxScale)};
}

Vec2d multiply(Vec2d first, Vec2d second) {
    return {first.x * second.x, first.y * second.y};
}

}  // namespace

void Viewport::setPixelScale(double pixelScale) {
    const double factor = kDefaultScale * pixelScale / m_defaultScale;
    m_defaultScale *= factor;
    m_scale = clampScale(m_scale * factor);
    m_targetScale = clampScale(m_targetScale * factor);
    m_zoomAnchor *= static_cast<float>(factor);
}

void Viewport::setCanvas(const sf::FloatRect& canvas, const sf::FloatRect& focus, Keep keep) {
    if (keep == Keep::ScreenPositions && m_focus.size.x > 0.0f && m_focus.size.y > 0.0f) {
        // Keep the screen position of every world point: the anchor moved
        // by `focus_shift` pixels, so the world point at the anchor moves along.
        const Vec2d focus_shift = centerOf(focus) - centerOf(m_focus);
        m_center.x += focus_shift.x / m_scale.x;
        m_center.y -= focus_shift.y / m_scale.y;
    }
    m_canvas = canvas;
    m_focus = focus;
}

double Viewport::toScreenX(double worldX) const {
    return centerOf(m_focus).x + (worldX - m_center.x) * m_scale.x;
}

double Viewport::toScreenY(double worldY) const {
    return centerOf(m_focus).y - (worldY - m_center.y) * m_scale.y;
}

sf::Vector2f Viewport::toScreen(Vec2d world) const {
    return {static_cast<float>(toScreenX(world.x)), static_cast<float>(toScreenY(world.y))};
}

double Viewport::toWorldX(double screenX) const {
    return m_center.x + (screenX - centerOf(m_focus).x) / m_scale.x;
}

double Viewport::toWorldY(double screenY) const {
    return m_center.y - (screenY - centerOf(m_focus).y) / m_scale.y;
}

Vec2d Viewport::toWorld(sf::Vector2f screen) const {
    return {toWorldX(screen.x), toWorldY(screen.y)};
}

WorldBounds Viewport::visibleBounds() const {
    const double left = m_canvas.position.x;
    const double top = m_canvas.position.y;
    return {
        .left = toWorldX(left),
        .right = toWorldX(left + m_canvas.size.x),
        .bottom = toWorldY(top + m_canvas.size.y),
        .top = toWorldY(top),
    };
}

void Viewport::pan(sf::Vector2f pixelDelta) {
    m_center.x -= pixelDelta.x / m_scale.x;
    m_center.y += pixelDelta.y / m_scale.y;
}

void Viewport::zoom(sf::Vector2f screenAnchor, Vec2d factors) {
    if (!isValidFactor(factors.x) || !isValidFactor(factors.y)) return;
    m_zoomAnchor = screenAnchor;
    m_targetScale = clampScale(multiply(m_targetScale, factors));
}

void Viewport::zoomImmediately(sf::Vector2f screenAnchor, Vec2d factors) {
    if (!isValidFactor(factors.x) || !isValidFactor(factors.y)) return;
    // Keep any animation already in progress: its remaining part is preserved.
    const Vec2d remaining_zoom{m_targetScale.x / m_scale.x, m_targetScale.y / m_scale.y};
    setScaleAround(clampScale(multiply(m_scale, factors)), screenAnchor);
    m_targetScale = clampScale(multiply(m_scale, remaining_zoom));
}

sf::Vector2f Viewport::focusCenter() const {
    const auto center = centerOf(m_focus);
    return {static_cast<float>(center.x), static_cast<float>(center.y)};
}

void Viewport::update(double elapsed_seconds) {
    const Vec2d remaining_log_zoom{std::log(m_targetScale.x / m_scale.x),
                                   std::log(m_targetScale.y / m_scale.y)};
    if (std::abs(remaining_log_zoom.x) < kZoomTolerance &&
        std::abs(remaining_log_zoom.y) < kZoomTolerance) {
        setScaleAround(m_targetScale, m_zoomAnchor);
        return;
    }

    // Exponential approach in log-space, per axis: frame-rate independent
    // and smooth, and the ratio between the axes changes evenly too.
    const double zoom_fraction = 1.0 - std::exp(-kZoomSmoothing * elapsed_seconds);
    setScaleAround({m_scale.x * std::exp(remaining_log_zoom.x * zoom_fraction),
                    m_scale.y * std::exp(remaining_log_zoom.y * zoom_fraction)},
                   m_zoomAnchor);
}

void Viewport::reset() {
    m_center = {0.0, 0.0};
    m_scale = {m_defaultScale, m_defaultScale};
    m_targetScale = m_scale;
}

void Viewport::setScaleAround(Vec2d scale, sf::Vector2f anchor) {
    const Vec2d anchor_before = toWorld(anchor);
    m_scale = scale;
    const Vec2d anchor_after = toWorld(anchor);
    m_center += anchor_before - anchor_after;
}

}  // namespace gc::plot
