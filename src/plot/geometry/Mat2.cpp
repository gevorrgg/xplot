#include "plot/geometry/Mat2.hpp"

#include <cassert>
#include <cmath>

namespace gc::plot {

Mat2 Mat2::rotation(double radians) {
    const double cos = std::cos(radians);
    const double sin = std::sin(radians);
    return {cos, -sin, sin, cos};
}

PolarDecomposition polarDecompose(const Mat2& m) {
    assert(m.determinant() > 0.0);

    const double angle = std::atan2(m.c - m.b, m.a + m.d);
    Mat2 stretch = Mat2::rotation(-angle) * m;

    // Symmetric by construction; remove the rounding noise exactly.
    const double offDiagonal = (stretch.b + stretch.c) / 2.0;
    stretch.b = offDiagonal;
    stretch.c = offDiagonal;

    return {angle, stretch};
}

}  // namespace gc::plot
