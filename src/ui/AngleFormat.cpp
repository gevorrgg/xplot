#include "ui/AngleFormat.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>

namespace gc::ui {

std::string format_degrees(double degrees) {
    if (std::abs(degrees) < 1e-12) return "0";
    return std::format("{:.10g}", degrees);
}

std::string format_radians(double radians) {
    const double half_turns = radians / std::numbers::pi;
    for (int denominator = 1; denominator <= 12; ++denominator) {
        const double exact_numerator = half_turns * denominator;
        const double numerator = std::round(exact_numerator);
        if (std::abs(exact_numerator - numerator) > 1e-9 * std::max(1.0, std::abs(exact_numerator)))
            continue;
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
