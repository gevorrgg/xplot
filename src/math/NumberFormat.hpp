#pragma once

/// @file NumberFormat.hpp
/// @brief Typographically correct numbers: a real minus sign, `2·10⁻⁵` for `2e-05`.

#include <string>

namespace gc::math {

/// n for a @p number of d × 10ⁿ, 1 ≤ d < 10; a hair below a power of ten
/// counts as it. @p number must not be 0.
[[nodiscard]] int find_decimal_exponent(double number);

/// @p number with exactly @p decimals digits after the point: `−1.50`.
[[nodiscard]] std::string format_fixed(double number, int decimals);

/// @p number in scientific notation, its first factor rounded to @p decimals
/// digits after the point, without trailing zeros: `2·10⁶`, `10⁻⁵`, `−1.25·10⁸`.
[[nodiscard]] std::string format_scientific(double number, int decimals);

/// @p number for reading: rounded to @p significant_digits (whole numbers below
/// a million keep all of theirs), without trailing zeros, and in scientific
/// notation when very large or small: `−0.1235`, `12345`, `1.234·10⁻⁵`.
[[nodiscard]] std::string format_number(double number, int significant_digits = 4);

/// As many significant digits as tell @p number from one @p resolution away,
/// from 4 to the 15 a double holds.
[[nodiscard]] int choose_significant_digits(double number, double resolution);

}  // namespace gc::math
