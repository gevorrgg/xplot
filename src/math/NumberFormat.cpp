#include "math/NumberFormat.hpp"

#include "math/Formatter.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <string_view>

namespace gc::math {
namespace {

constexpr std::string_view minus = "−";

/// Below this a computed value is taken for a rounding error of 0.
constexpr double zero_threshold = 1e-12;

/// format_number() writes 10ⁿ plainly for n from min_plain_exponent up to, but
/// not including, max_plain_exponent (more if the digits asked for reach further).
constexpr int min_plain_exponent = -4;
constexpr int max_plain_exponent = 6;

std::string replace_minus(std::string text);
std::string remove_trailing_zeros(std::string text);

}  // namespace

std::string format_number(double number, int significant_digits) {
    if (std::abs(number) < zero_threshold) return "0";
    if (!std::isfinite(number)) return replace_minus(std::format("{}", number));

    const int exponent = find_decimal_exponent(number);
    if (exponent < min_plain_exponent ||
        exponent >= std::max(max_plain_exponent, significant_digits)) {
        return format_scientific(number, significant_digits - 1);
    }
    const int decimals = std::max(0, significant_digits - 1 - exponent);
    return replace_minus(remove_trailing_zeros(std::format("{:.{}f}", number, decimals)));
}

int find_decimal_exponent(double number) {
    return static_cast<int>(std::floor(std::log10(std::abs(number)) + 1e-9));
}

std::string format_scientific(double number, int decimals) {
    const std::string text = std::format("{:.{}e}", number, decimals);  // -1.250e+08
    const std::size_t exponent_position = text.find('e');
    if (exponent_position == std::string::npos) return replace_minus(text);  // inf, nan

    const std::string mantissa = remove_trailing_zeros(text.substr(0, exponent_position));
    const int exponent = std::stoi(text.substr(exponent_position + 1));
    const std::string power_of_ten =
        "10" + math::to_superscript(std::to_string(exponent)).value_or("");
    if (mantissa == "1") return power_of_ten;
    if (mantissa == "-1") return replace_minus("-" + power_of_ten);
    return replace_minus(mantissa + "·" + power_of_ten);
}

std::string format_fixed(double number, int decimals) {
    return replace_minus(std::format("{:.{}f}", number, decimals));
}

int choose_significant_digits(double number, double resolution) {
    constexpr int fewest_digits = 4;
    constexpr int most_digits = 15;
    if (number == 0.0 || !std::isfinite(number) || !std::isfinite(resolution) || resolution <= 0.0)
        return fewest_digits;
    return std::clamp(find_decimal_exponent(number) - find_decimal_exponent(resolution) + 1,
                      fewest_digits, most_digits);
}

namespace {

/// Replaces a leading ASCII hyphen with a typographic minus.
std::string replace_minus(std::string text) {
    if (!text.empty() && text.front() == '-') text.replace(0, 1, minus);
    return text;
}

/// `1.50` → `1.5`, `2.00` → `2`; `100` stays.
std::string remove_trailing_zeros(std::string text) {
    if (!text.contains('.')) return text;
    text.erase(text.find_last_not_of('0') + 1);
    if (text.back() == '.') text.pop_back();
    return text;
}

}  // namespace
}  // namespace gc::math
