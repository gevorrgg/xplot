#include "ui/AngleFormat.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>

namespace gc::ui {

std::string formatDegrees(double degrees) {
    if (std::abs(degrees) < 1e-12) return "0";
    return std::format("{:.10g}", degrees);
}

std::string formatRadians(double radians) {
    const double turns = radians / std::numbers::pi;
    for (int denominator = 1; denominator <= 12; ++denominator) {
        const double scaled = turns * denominator;
        const double numerator = std::round(scaled);
        if (std::abs(scaled - numerator) > 1e-9 * std::max(1.0, std::abs(scaled))) continue;
        if (numerator == 0.0) return "0";
        std::string text = numerator < 0.0 ? "-" : "";
        if (std::abs(numerator) != 1.0) text += std::format("{:.0f}", std::abs(numerator));
        text += "pi";
        if (denominator > 1) text += std::format("/{}", denominator);
        return text;
    }
    return std::format("{:.10g}", radians);
}

}  // namespace gc::ui
