#include "plot/geometry/Mat2.hpp"

#include <cassert>
#include <cmath>

namespace gc::plot {

Mat2 Mat2::rotation(double radians) {
    const double cos = std::cos(radians);
    const double sin = std::sin(radians);
    return {cos, -sin, sin, cos};
}

PolarDecomposition polar_decompose(const Mat2& matrix) {
    assert(matrix.determinant() > 0.0);

    const double angle = std::atan2(matrix.c - matrix.b, matrix.a + matrix.d);
    Mat2 stretch = Mat2::rotation(-angle) * matrix;

    // Symmetric by construction; remove the rounding noise exactly.
    const double off_diagonal = (stretch.b + stretch.c) / 2.0;
    stretch.b = off_diagonal;
    stretch.c = off_diagonal;

    return {angle, stretch};
}

}  // namespace gc::plot
