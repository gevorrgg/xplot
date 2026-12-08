#include "plot/Viewport.hpp"

#include <algorithm>
#include <cmath>

namespace gc::plot {
namespace {

constexpr double kMinScale = 1e-6;
constexpr double kMaxScale = 1e9;

/// Speed of the zoom animation: larger values catch up faster.
constexpr double kZoomSmoothing = 14.0;

sf::Vector2<double> centerOf(const sf::FloatRect& canvas) {
    return {canvas.position.x + canvas.size.x / 2.0, canvas.position.y + canvas.size.y / 2.0};
}

}  // namespace

double Viewport::toScreenX(double worldX) const {
    return centerOf(m_canvas).x + (worldX - m_center.x) * m_scale;
}

double Viewport::toScreenY(double worldY) const {
    return centerOf(m_canvas).y - (worldY - m_center.y) * m_scale;
}

sf::Vector2f Viewport::toScreen(Vec2d world) const {
    return {static_cast<float>(toScreenX(world.x)), static_cast<float>(toScreenY(world.y))};
}

double Viewport::toWorldX(double screenX) const {
    return m_center.x + (screenX - centerOf(m_canvas).x) / m_scale;
}

double Viewport::toWorldY(double screenY) const {
    return m_center.y - (screenY - centerOf(m_canvas).y) / m_scale;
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
    m_center.x -= pixelDelta.x / m_scale;
    m_center.y += pixelDelta.y / m_scale;
}

void Viewport::zoom(sf::Vector2f screenAnchor, double factor) {
    if (!(factor > 0.0) || !std::isfinite(factor)) return;
    m_zoomAnchor = screenAnchor;
    m_targetScale = std::clamp(m_targetScale * factor, kMinScale, kMaxScale);
}

void Viewport::zoomImmediately(sf::Vector2f screenAnchor, double factor) {
    if (!(factor > 0.0) || !std::isfinite(factor)) return;
    // Keep any animation already in progress: its remaining part is preserved.
    const double pending = m_targetScale / m_scale;
    setScaleAround(std::clamp(m_scale * factor, kMinScale, kMaxScale), screenAnchor);
    m_targetScale = std::clamp(m_scale * pending, kMinScale, kMaxScale);
}

sf::Vector2f Viewport::canvasCenter() const {
    const auto center = centerOf(m_canvas);
    return {static_cast<float>(center.x), static_cast<float>(center.y)};
}

void Viewport::update(double dtSeconds) {
    const double remaining = std::log(m_targetScale / m_scale);
    if (std::abs(remaining) < 1e-4) {
        setScaleAround(m_targetScale, m_zoomAnchor);
        return;
    }

    // Exponential approach in log-space: frame-rate independent and smooth.
    const double t = 1.0 - std::exp(-kZoomSmoothing * dtSeconds);
    setScaleAround(m_scale * std::exp(remaining * t), m_zoomAnchor);
}

void Viewport::reset() {
    m_center = {0.0, 0.0};
    m_scale = m_defaultScale;
    m_targetScale = m_defaultScale;
}

void Viewport::setScaleAround(double scale, sf::Vector2f anchor) {
    const Vec2d anchored = toWorld(anchor);
    m_scale = scale;
    const Vec2d drifted = toWorld(anchor);
    m_center += anchored - drifted;
}

}  // namespace gc::plot
