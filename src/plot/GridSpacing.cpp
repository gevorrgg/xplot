#include "plot/GridSpacing.hpp"

#include "math/Formatter.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace gc::plot {
namespace {

constexpr std::string_view kMinus = "−";

/// Replaces a leading ASCII hyphen with a typographic minus.
std::string withTypographicMinus(std::string text) {
    if (!text.empty() && text.front() == '-') text.replace(0, 1, kMinus);
    return text;
}

/// `2·10⁶`, `10⁻⁵`, `−5·10⁸`
std::string scientific(double value) {
    const int exponent = static_cast<int>(std::floor(std::log10(std::abs(value))));
    const double mantissa = value / std::pow(10.0, exponent);
    const std::string power = "10" + math::toSuperscript(std::to_string(exponent)).value_or("");

    std::string mantissaText = std::format("{:.3g}", mantissa);
    if (mantissaText == "1") return power;
    if (mantissaText == "-1") return withTypographicMinus("-" + power);
    return withTypographicMinus(mantissaText + "·" + power);
}

}  // namespace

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

    if (step >= 1e5 || step < 1e-4) return scientific(value);

    const int decimals = std::max(0, -static_cast<int>(std::floor(std::log10(step) + 1e-9)));
    return withTypographicMinus(std::format("{:.{}f}", value, decimals));
}

}  // namespace gc::plot
