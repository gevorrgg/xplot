#pragma once

/// @file Palette.hpp
/// @brief Colors of the plot: curves, grid, axes and labels.

#include <SFML/Graphics/Color.hpp>

#include <array>

namespace gc::plot {

/// Distinct, saturated colors assigned to new graphs in order.
/// Chosen to stay readable on a white background and to differ from each
/// other for common forms of color blindness.
inline constexpr std::array<sf::Color, 8> kGraphColors{
    sf::Color(214, 69, 65),    // red
    sf::Color(45, 112, 179),   // blue
    sf::Color(56, 140, 70),    // green
    sf::Color(124, 77, 184),   // purple
    sf::Color(236, 128, 30),   // orange
    sf::Color(20, 160, 170),   // teal
    sf::Color(200, 60, 140),   // magenta
    sf::Color(40, 40, 48),     // graphite
};

/// Colors of everything on the canvas that is not a curve.
namespace canvas {
inline constexpr sf::Color kBackground(252, 252, 253);
inline constexpr sf::Color kMinorGrid(238, 239, 243);
inline constexpr sf::Color kMajorGrid(214, 216, 224);
inline constexpr sf::Color kAxis(70, 72, 84);
inline constexpr sf::Color kLabel(96, 99, 112);
inline constexpr sf::Color kLabelHalo(252, 252, 253, 230);
inline constexpr sf::Color kBasisI(28, 150, 80);  ///< î: green
inline constexpr sf::Color kBasisJ(222, 74, 50);  ///< ĵ: red
inline constexpr sf::Color kIntersection(52, 54, 64);       ///< ring of an intersection marker
inline constexpr sf::Color kIntersectionFill(255, 255, 255);
}  // namespace canvas

}  // namespace gc::plot
