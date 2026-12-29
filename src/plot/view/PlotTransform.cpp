#include "plot/view/PlotTransform.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace gc::plot {

Vec2d PlotTransform::to_screen_exact(Vec2d coordinates) const {
    const Vec2d standard = m_basis.to_standard(coordinates);
    return {m_viewport.to_screen_x(standard.x), m_viewport.to_screen_y(standard.y)};
}

sf::Vector2f PlotTransform::to_screen(Vec2d coordinates) const {
    return sf::Vector2f(to_screen_exact(coordinates));
}

Vec2d PlotTransform::to_coordinates(sf::Vector2f screen) const {
    return m_basis.to_coordinates(m_viewport.to_world(screen));
}

Mat2 PlotTransform::screen_matrix() const {
    return m_viewport.linear_part() * m_basis.matrix();
}

CoordinateRange PlotTransform::visible_range() const {
    const sf::FloatRect& canvas = m_viewport.canvas();
    const sf::Vector2f min = canvas.position;
    const sf::Vector2f max = canvas.position + canvas.size;
    const std::array corners{
        to_coordinates({min.x, min.y}),
        to_coordinates({max.x, min.y}),
        to_coordinates({min.x, max.y}),
        to_coordinates({max.x, max.y}),
    };

    CoordinateRange range{corners[0].x, corners[0].x, corners[0].y, corners[0].y};
    for (const Vec2d& corner : corners) {
        range.u_min = std::min(range.u_min, corner.x);
        range.u_max = std::max(range.u_max, corner.x);
        range.v_min = std::min(range.v_min, corner.y);
        range.v_max = std::max(range.v_max, corner.y);
    }
    return range;
}

double PlotTransform::pixels_per_unit_u() const {
    return screen_matrix().column0().length();
}

double PlotTransform::pixels_between_u_lines() const {
    const Mat2 matrix = screen_matrix();
    return std::abs(matrix.determinant()) / matrix.column1().length();
}

double PlotTransform::pixels_between_v_lines() const {
    const Mat2 matrix = screen_matrix();
    return std::abs(matrix.determinant()) / matrix.column0().length();
}

}  // namespace gc::plot
