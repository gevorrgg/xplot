#pragma once

/// @file Formatter.hpp
/// @brief Converts plain-text formulas into typeset-looking Unicode.
///
/// The output is meant to be rendered with a math font (STIX Two Math):
///
/// | input              | output          |
/// |--------------------|-----------------|
/// | `x^2 - 2*x`        | 𝑥² − 2𝑥         |
/// | `sqrt(x) * pi`     | √𝑥·π            |
/// | `abs(x-1)`         | \|𝑥 − 1\|       |
/// | `x <= 3`           | 𝑥 ≤ 3           |
///
/// Formatting is best-effort and never fails: anything it cannot typeset
/// (e.g. a complex exponent) is printed as typed.

#include <optional>
#include <string>
#include <string_view>

namespace gc::math {

/// Formats a user formula as UTF-8 text with mathematical glyphs.
/// A leading `y =` / `f(x) =` is removed.
[[nodiscard]] std::string to_pretty_math(std::string_view source);

/// Converts @p text to Unicode superscript characters (`-12` → `⁻¹²`).
/// Returns std::nullopt if some character has no superscript form.
[[nodiscard]] std::optional<std::string> to_superscript(std::string_view text);

/// Returns the Mathematical Italic form of a single Latin letter
/// (`x` → `𝑥`), or the input unchanged if it is not a single letter.
[[nodiscard]] std::string to_math_italic(std::string_view name);

}  // namespace gc::math
