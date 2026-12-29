#include "app/ThemeTransition.hpp"

#include <SFML/Graphics/Sprite.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace gc {
namespace {

/// Keeps the old picture outside the circle (or, inward, inside it), fading
/// over a pixel and a half either side of its edge so the edge is smooth.
///
/// The circle is the upper layer — the new theme growing outward, the old
/// one shrinking inward — and casts a soft shadow on what is around it:
/// darkest at its edge, gone `shadowWidth` pixels out (quadratic falloff).
/// Outward the shadow darkens the old picture; inward, where the picture is
/// not drawn, it is drawn as translucent black over the new frame below.
///
/// The picture's own alpha is ignored: translucent panels leave the window's
/// alpha below 1 where they were drawn, and the new theme would show through
/// them. gl_FragCoord counts from the bottom of the window, so the centre is
/// given that way.
constexpr const char* kFragmentShader = R"(
uniform sampler2D snapshot;
uniform vec2 center;
uniform float radius;
uniform float inward;
uniform float shadowWidth;
uniform float shadowStrength;

void main() {
    vec3 color = texture2D(snapshot, gl_TexCoord[0].xy).rgb;
    float distanceToCenter = distance(gl_FragCoord.xy, center);
    float outside = smoothstep(radius - 1.5, radius + 1.5, distanceToCenter);
    float fall = 1.0 - clamp((distanceToCenter - radius) / shadowWidth, 0.0, 1.0);
    float shadow = shadowStrength * fall * fall * outside;

    if (inward > 0.5) {
        // The picture inside the circle; its shadow over the new frame outside.
        float keep = 1.0 - outside;
        float alpha = keep + (1.0 - keep) * shadow;
        gl_FragColor = vec4(alpha > 0.0 ? color * keep / alpha : vec3(0.0), alpha);
    } else {
        // The picture outside the circle, darkened near its edge.
        gl_FragColor = vec4(color * (1.0 - shadow), outside);
    }
}
)";

/// How dark the shadow is at the circle's edge, 0 … 1.
constexpr float kShadowStrength = 0.38f;

}  // namespace

bool ThemeTransition::ensureShader() {
    if (m_shader) return true;
    if (m_has_shader_failed || !sf::Shader::isAvailable()) return false;
    sf::Shader shader;
    if (!shader.loadFromMemory(kFragmentShader, sf::Shader::Type::Fragment)) {
        m_has_shader_failed = true;
        return false;
    }
    m_shader.emplace(std::move(shader));
    return true;
}

bool ThemeTransition::capture(const sf::RenderWindow& window) {
    m_is_ready = false;
    if (!ensureShader()) return false;
    const sf::Vector2u size = window.getSize();
    if (size.x == 0 || size.y == 0) return false;
    if (!m_snapshot) m_snapshot.emplace();
    if (m_snapshot->getSize() != size && !m_snapshot->resize(size)) return false;
    m_snapshot->update(window);
    m_is_ready = true;
    return true;
}

void ThemeTransition::start(sf::Vector2f center, sf::Vector2f size, Direction direction, float shadowWidth) {
    if (!m_is_ready) return;
    m_is_ready = false;
    m_direction = direction;
    m_shadowWidth = std::max(1.0f, shadowWidth);
    m_center = center;
    m_windowHeight = size.y;
    // Far enough to reach the farthest corner.
    const std::array corners{sf::Vector2f{0.0f, 0.0f}, sf::Vector2f{size.x, 0.0f}, sf::Vector2f{0.0f, size.y}, size};
    m_finalRadius = 0.0f;
    for (const sf::Vector2f corner : corners) m_finalRadius = std::max(m_finalRadius, (corner - center).length());
    m_finalRadius += m_shadowWidth + 2.0f;  // the shadow leaves the window too
    m_progress = 0.0;
}

float ThemeTransition::compute_radius(double progress, float finalRadius) {
    // Cubic ease-in-out, as the sidebar: a gentle start and a gentle finish.
    const double clamped_progress = std::clamp(progress, 0.0, 1.0);
    const double eased_progress = clamped_progress < 0.5
                                      ? 4.0 * clamped_progress * clamped_progress * clamped_progress
                                      : 1.0 - std::pow(2.0 - 2.0 * clamped_progress, 3.0) / 2.0;
    return static_cast<float>(eased_progress) * finalRadius;
}

void ThemeTransition::draw(sf::RenderTarget& target, double elapsed_seconds) {
    if (!m_progress || !m_shader || !m_snapshot) return;
    *m_progress += std::clamp(elapsed_seconds, 0.0, 0.1) / duration_seconds;
    if (*m_progress >= 1.0) {
        m_progress.reset();
        return;
    }

    m_shader->setUniform("snapshot", sf::Shader::CurrentTexture);
    m_shader->setUniform("center", sf::Glsl::Vec2{m_center.x, m_windowHeight - m_center.y});
    // Outward the circle of the new theme grows from 0; inward the circle of
    // the old one shrinks to 0, the same motion played backwards.
    const bool is_inward = m_direction == Direction::Inward;
    const float radius = compute_radius(is_inward ? 1.0 - *m_progress : *m_progress, m_finalRadius);
    m_shader->setUniform("radius", radius);
    m_shader->setUniform("inward", is_inward ? 1.0f : 0.0f);
    m_shader->setUniform("shadowWidth", m_shadowWidth);
    // A small circle casts a small shadow: it grows in from nothing and,
    // inward, shrinks away with the circle.
    m_shader->setUniform("shadowStrength", kShadowStrength * std::clamp(radius / m_shadowWidth, 0.0f, 1.0f));

    // The picture fills the window pixel for pixel, whatever the view.
    const sf::View previous_view = target.getView();
    const sf::Vector2f size(m_snapshot->getSize());
    target.setView(sf::View(sf::FloatRect({0.0f, 0.0f}, size)));
    sf::Sprite picture(*m_snapshot);
    target.draw(picture, &*m_shader);
    target.setView(previous_view);
}

}  // namespace gc
