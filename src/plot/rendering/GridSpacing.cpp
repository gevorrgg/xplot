#include "plot/rendering/GridSpacing.hpp"

#include "math/NumberFormat.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace gc::plot {

GridSpacing choose_grid_spacing(double pixels_per_unit, double min_major_pixels) {
    const double min_step = min_major_pixels / pixels_per_unit;
    double magnitude = std::pow(10.0, std::floor(std::log10(min_step)));

    constexpr std::array<double, 3> mantissas{1.0, 2.0, 5.0};
    for (int attempt = 0; attempt < 2; ++attempt, magnitude *= 10.0) {
        for (const double mantissa : mantissas) {
            const double step = mantissa * magnitude;
            if (step >= min_step * (1.0 - 1e-9)) {
                return {.major = step, .minor = step / (mantissa == 2.0 ? 4.0 : 5.0)};
            }
        }
    }
    return {.major = magnitude, .minor = magnitude / 5.0};  // unreachable in practice
}

std::string format_tick_label(double coordinate, double step) {
    if (std::abs(coordinate) < step * 1e-6) return "0";

    // A fine grid far from zero numbers ordinary values: 1.00002, not 1.00002·10⁰.
    const bool is_tiny = step < 1e-4 && std::abs(coordinate) < 1e-3 * (1.0 - 1e-9);
    const int step_exponent = math::find_decimal_exponent(step);
    if (step >= 1e5 || is_tiny) {
        return math::format_scientific(
            coordinate, std::max(0, math::find_decimal_exponent(coordinate) - step_exponent));
    }
    return math::format_fixed(coordinate, std::max(0, -step_exponent));
}

}  // namespace gc::plot
