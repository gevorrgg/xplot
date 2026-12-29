#pragma once

/// @file PlotDrag.hpp
/// @brief Dragging on the plot: panning the view or moving a basis vector.

#include "plot/geometry/Vec2.hpp"
#include "plot/view/AnimatedBasis.hpp"
#include "plot/view/Basis.hpp"
#include "plot/view/Viewport.hpp"

#include <SFML/System/Vector2.hpp>

#include <optional>

namespace gc::plot {

/// One drag at a time, from the press of the mouse button to its release.
///
/// Started on the tip of î or ĵ it moves that vector; anywhere else it pans
/// the view. All positions are in pixels.
class PlotDrag {
public:
    /// Both must outlive this object.
    PlotDrag(Viewport& viewport, AnimatedBasis& basis) : m_viewport(viewport), m_basis(basis) {}

    /// Starts a drag at @p mouse, of the vector whose tip is there (@p grabbed_vector)
    /// or, without one, of the view.
    void begin(sf::Vector2f mouse, std::optional<BasisVector> grabbed_vector);

    /// The mouse moved; nothing happens unless a drag is on. With @p should_snap a
    /// vector's tip is pulled onto round coordinates.
    void move_to(sf::Vector2f mouse, bool should_snap);

    /// Ends the drag: the button was released, or its release will not be
    /// heard of (the window lost focus). Does nothing if none is on.
    void end();

    /// True while the drag moves the camera rather than a basis vector.
    [[nodiscard]] bool is_panning() const { return m_anchor && !m_vector; }

    /// The basis vector being dragged, if any.
    [[nodiscard]] std::optional<BasisVector> vector() const { return m_vector; }

private:
    void move_vector(BasisVector basis_vector, sf::Vector2f tip, bool should_snap);

    /// Pulls @p tip (world coordinates) onto a round coordinate when it is
    /// within a few pixels of one, per axis; elsewhere it moves freely.
    [[nodiscard]] Vec2d snap_to_round_values(Vec2d tip) const;

    Viewport& m_viewport;
    AnimatedBasis& m_basis;
    std::optional<sf::Vector2f> m_anchor;  ///< the last mouse position, while a drag is on
    std::optional<BasisVector> m_vector;   ///< what is dragged, unless it is the view
    sf::Vector2f m_grab_offset;  ///< from the mouse to the dragged tip, so the tip does not jump
};

}  // namespace gc::plot
