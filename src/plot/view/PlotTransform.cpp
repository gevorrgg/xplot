#include "plot/view/PlotTransform.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace gc::plot {

Vec2d PlotTransform::toScreenExact(Vec2d coordinates) const {
    const Vec2d standard = m_basis.toStandard(coordinates);
    return {m_viewport.toScreenX(standard.x), m_viewport.toScreenY(standard.y)};
}

sf::Vector2f PlotTransform::toScreen(Vec2d coordinates) const {
    return sf::Vector2f(toScreenExact(coordinates));
}

Vec2d PlotTransform::toCoordinates(sf::Vector2f screen) const {
    return m_basis.toCoordinates(m_viewport.toWorld(screen));
}

Mat2 PlotTransform::screenMatrix() const { return m_viewport.linearPart() * m_basis.matrix(); }

CoordinateRange PlotTransform::visibleRange() const {
    const sf::FloatRect& canvas = m_viewport.canvas();
    const sf::Vector2f min = canvas.position;
    const sf::Vector2f max = canvas.position + canvas.size;
    const std::array corners{
        toCoordinates({min.x, min.y}),
        toCoordinates({max.x, min.y}),
        toCoordinates({min.x, max.y}),
        toCoordinates({max.x, max.y}),
    };

    CoordinateRange range{corners[0].x, corners[0].x, corners[0].y, corners[0].y};
    for (const Vec2d& corner : corners) {
        range.uMin = std::min(range.uMin, corner.x);
        range.uMax = std::max(range.uMax, corner.x);
        range.vMin = std::min(range.vMin, corner.y);
        range.vMax = std::max(range.vMax, corner.y);
    }
    return range;
}

double PlotTransform::pixelsPerUnitU() const { return screenMatrix().column0().length(); }

double PlotTransform::pixelsBetweenULines() const {
    const Mat2 matrix = screenMatrix();
    return std::abs(matrix.determinant()) / matrix.column1().length();
}

double PlotTransform::pixelsBetweenVLines() const {
    const Mat2 matrix = screenMatrix();
    return std::abs(matrix.determinant()) / matrix.column0().length();
}

}  // namespace gc::plot
