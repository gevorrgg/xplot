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
    /// @param showBasisVectors whether î and ĵ are drawn on the plot.
    void draw(plot::AnimatedBasis& basis, bool& showBasisVectors);

private:
    void drawVectorInput(plot::AnimatedBasis& basis, plot::BasisVector basis_vector);
    void drawPresets(plot::AnimatedBasis& basis);
    void drawRotation(plot::AnimatedBasis& basis);
    void setAngleUnit(bool use_radians);

    std::optional<plot::BasisError> m_basisError;  ///< why the last edit of î or ĵ was refused

    std::string m_angleText = "30";  ///< the rotation angle as typed (a number or e.g. pi/6)
    bool m_angleInRadians = false;   ///< unit of m_angleText
    std::string m_angleError;        ///< why the angle could not be used; empty if fine
};

}  // namespace gc::ui
