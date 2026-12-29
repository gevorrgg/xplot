#include "plot/view/PlotDrag.hpp"

#include "plot/Picking.hpp"
#include "plot/rendering/GridSpacing.hpp"
#include "plot/view/PlotTransform.hpp"

#include <cmath>

namespace gc::plot {
namespace {

/// Dragged basis vectors are pulled onto round coordinates (multiples of a
/// 1-2-5 step at least kSnapSpacing logical points apart) when they come
/// within kSnapRadius points of one; in between they move freely.
constexpr double kSnapSpacing = 30.0;
constexpr double kSnapRadius = 5.0;

}  // namespace

void PlotDrag::begin(sf::Vector2f mouse, std::optional<BasisVector> grabbed_vector) {
    m_anchor = mouse;
    m_vector = grabbed_vector;
    if (grabbed_vector)
        m_grabOffset =
            locate_basis_vector_tip(PlotTransform(m_viewport, m_basis.current()), *grabbed_vector) -
            mouse;
}

void PlotDrag::moveTo(sf::Vector2f mouse, bool should_snap) {
    if (!m_anchor) return;
    if (m_vector) {
        moveVector(*m_vector, mouse + m_grabOffset, should_snap);
    } else {
        m_viewport.pan(mouse - *m_anchor);
    }
    m_anchor = mouse;
}

void PlotDrag::end() {
    m_anchor.reset();
    m_vector.reset();
}

void PlotDrag::moveVector(BasisVector basis_vector, sf::Vector2f tip, bool should_snap) {
    // Basis vectors are given in standard coordinates, the camera's world
    // coordinates: the tip follows the mouse in world space.
    Vec2d target = m_viewport.toWorld(tip);
    if (should_snap) target = snapToRoundValues(target);

    // The basis glides to the new tip (AnimatedBasis::follow), which hides
    // the steps between mouse events. The other vector is taken from the
    // target, where the drag is heading. A position that would make î and ĵ
    // (nearly) parallel is skipped: the vector keeps its last valid target.
    if (const auto basis = m_basis.target().with_vector(basis_vector, target))
        m_basis.follow(*basis);
}

Vec2d PlotDrag::snapToRoundValues(Vec2d tip) const {
    // Each axis separately: X and Y may be zoomed differently.
    const Vec2d scale = m_viewport.scale();
    const double pixelScale = m_viewport.pixelScale();
    const auto snap_coordinate = [&](double coordinate, double pixelsPerUnit) {
        const double step = chooseGridSpacing(pixelsPerUnit, kSnapSpacing * pixelScale).major;
        const double nearest = std::round(coordinate / step) * step;
        const bool is_near =
            std::abs(nearest - coordinate) * pixelsPerUnit <= kSnapRadius * pixelScale;
        return is_near ? nearest : coordinate;
    };
    return {snap_coordinate(tip.x, scale.x), snap_coordinate(tip.y, scale.y)};
}

}  // namespace gc::plot
