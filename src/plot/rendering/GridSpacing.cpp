#include "plot/rendering/GridSpacing.hpp"

#include "math/NumberFormat.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace gc::plot {

GridSpacing chooseGridSpacing(double pixelsPerUnit, double minMajorPixels) {
    const double minStep = minMajorPixels / pixelsPerUnit;
    double magnitude = std::pow(10.0, std::floor(std::log10(minStep)));

    constexpr std::array<double, 3> kMantissas{1.0, 2.0, 5.0};
    for (int attempt = 0; attempt < 2; ++attempt, magnitude *= 10.0) {
        for (const double mantissa : kMantissas) {
            const double step = mantissa * magnitude;
            if (step >= minStep * (1.0 - 1e-9)) {
                return {.major = step, .minor = step / (mantissa == 2.0 ? 4.0 : 5.0)};
            }
        }
    }
    return {.major = magnitude, .minor = magnitude / 5.0};  // unreachable in practice
}

std::string formatTickLabel(double value, double step) {
    if (std::abs(value) < step * 1e-6) return "0";

    // A fine grid far from zero numbers ordinary values: 1.00002, not 1.00002·10⁰.
    const bool tiny = step < 1e-4 && std::abs(value) < 1e-3 * (1.0 - 1e-9);
    const int stepExponent = math::find_decimal_exponent(step);
    if (step >= 1e5 || tiny) {
        return math::formatScientific(
            value, std::max(0, math::find_decimal_exponent(value) - stepExponent));
    }
    return math::formatFixed(value, std::max(0, -stepExponent));
}

}  // namespace gc::plot
