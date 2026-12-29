#pragma once

/// @file AngleFormat.hpp
/// @brief Angles as editable text, in degrees or as fractions of π.

#include <string>

namespace gc::ui {

/// An angle in degrees as editable text: plain digits, no exponent glyphs.
/// `30` → "30", `22.5` → "22.5".
[[nodiscard]] std::string format_degrees(double degrees);

/// An angle in radians as editable text, as a fraction of π when it is one
/// with a small denominator (`pi/6`, `-3pi/4`, `2pi`) — what people type and
/// read — and as a plain number otherwise.
[[nodiscard]] std::string format_radians(double radians);

}  // namespace gc::ui
