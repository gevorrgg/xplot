#pragma once

/// @file BasisEditor.hpp
/// @brief The sidebar's "Coordinate basis" section.

#include "plot/view/AnimatedBasis.hpp"

#include <optional>
#include <string>

namespace gc::ui {

/// Edits î and ĵ: their components can be typed, presets animate to common
/// bases, the plane can be rotated by an angle in degrees or radians, and
/// the determinant tells how the basis changes areas and orientation.
class BasisEditor {
public:
    /// @param basis            the basis being edited; presets and rotation animate it.
    /// @param show_basis_vectors whether î and ĵ are drawn on the plot.
    void draw(plot::AnimatedBasis& basis, bool& show_basis_vectors);

private:
    void draw_vector_input(plot::AnimatedBasis& basis, plot::BasisVector basis_vector);
    void draw_presets(plot::AnimatedBasis& basis);
    void draw_rotation(plot::AnimatedBasis& basis);
    void set_angle_unit(bool use_radians);

    std::optional<plot::BasisError> m_basis_error;  ///< why the last edit of î or ĵ was refused

    std::string m_angle_text = "30";  ///< the rotation angle as typed (a number or e.g. pi/6)
    bool m_angle_in_radians = false;  ///< unit of m_angle_text
    std::string m_angle_error;        ///< why the angle could not be used; empty if fine
};

}  // namespace gc::ui
