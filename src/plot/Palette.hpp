#pragma once

/// @file Palette.hpp
/// @brief Colors of the plot: curves, grid, axes and labels, in a light and
/// a dark theme.

#include <SFML/Graphics/Color.hpp>

#include <array>

namespace gc::plot {

/// Distinct, saturated colors assigned to new graphs in order.
/// Chosen to stay readable on a white background and to differ from each
/// other for common forms of color blindness. On a dark background they are
/// drawn lighter (CanvasTheme::adapt_curve_color()).
inline constexpr std::array<sf::Color, 8> graph_colors{
    sf::Color(214, 69, 65),   // red
    sf::Color(45, 112, 179),  // blue
    sf::Color(56, 140, 70),   // green
    sf::Color(124, 77, 184),  // purple
    sf::Color(236, 128, 30),  // orange
    sf::Color(20, 160, 170),  // teal
    sf::Color(200, 60, 140),  // magenta
    sf::Color(40, 40, 48),    // graphite
};

/// @p color as drawn on a dark background: colors darker than a mid tone
/// are lifted to it (in HSL lightness, keeping hue and saturation), so the
/// blue stays blue but readable and the graphite becomes a light grey.
/// Unchanged when @p is_dark is false.
[[nodiscard]] sf::Color adapt_to_background(sf::Color color, bool is_dark);

/// Colors of everything on the canvas that is not a curve.
struct CanvasTheme {
    bool is_dark;                ///< light curves on a dark background
    sf::Color background;        ///< behind everything
    sf::Color minor_grid;        ///< lines between the labelled ones
    sf::Color major_grid;        ///< lines with a label
    sf::Color axis;              ///< the two axes
    sf::Color label;             ///< numbers along the axes
    sf::Color label_halo;        ///< outline that keeps a label readable over lines
    sf::Color basis_i;           ///< î: green
    sf::Color basis_j;           ///< ĵ: red
    sf::Color intersection;      ///< ring of a marker where two graphs meet
    sf::Color intersection_fill;  ///< inside of every marker

    /// A graph's color as drawn on this background.
    [[nodiscard]] sf::Color adapt_curve_color(sf::Color color) const {
        return adapt_to_background(color, is_dark);
    }
};

/// The canvas of the light theme.
inline constexpr CanvasTheme light_canvas{
    .is_dark = false,
    .background = sf::Color(252, 252, 253),
    .minor_grid = sf::Color(238, 239, 243),
    .major_grid = sf::Color(214, 216, 224),
    .axis = sf::Color(70, 72, 84),
    .label = sf::Color(96, 99, 112),
    .label_halo = sf::Color(252, 252, 253, 230),
    .basis_i = sf::Color(28, 150, 80),
    .basis_j = sf::Color(222, 74, 50),
    .intersection = sf::Color(52, 54, 64),
    .intersection_fill = sf::Color(255, 255, 255),
};

/// The canvas of the dark theme.
inline constexpr CanvasTheme dark_canvas{
    .is_dark = true,
    .background = sf::Color(23, 24, 28),
    .minor_grid = sf::Color(34, 36, 42),
    .major_grid = sf::Color(52, 55, 64),
    .axis = sf::Color(168, 172, 186),
    .label = sf::Color(138, 142, 156),
    .label_halo = sf::Color(23, 24, 28, 230),
    .basis_i = sf::Color(72, 200, 122),
    .basis_j = sf::Color(255, 112, 92),
    .intersection = sf::Color(218, 220, 228),
    .intersection_fill = sf::Color(23, 24, 28),
};

/// The canvas colors of the light or the dark theme.
[[nodiscard]] constexpr const CanvasTheme& canvas_theme(bool is_dark) {
    return is_dark ? dark_canvas : light_canvas;
}

}  // namespace gc::plot
