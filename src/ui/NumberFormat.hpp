#pragma once

/// @file NumberFormat.hpp
/// @brief Short, typographically correct numbers for on-screen readouts.

#include <cmath>
#include <format>
#include <string>

namespace gc::ui {

/// Formats @p value with 4 significant digits and a real minus sign:
/// `-0.12345` → `−0.1235`.
[[nodiscard]] inline std::string formatNumber(double value) {
    if (std::abs(value) < 1e-12) return "0";
    std::string text = std::format("{:.4g}", value);
    if (text.front() == '-') text.replace(0, 1, "−");
    return text;
}

}  // namespace gc::ui
