#include "math/NumberFormat.hpp"

#include "math/Formatter.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <string_view>

namespace gc::math {
namespace {

constexpr std::string_view kMinus = "−";

/// Below this a computed value is taken for a rounding error of 0.
constexpr double kZero = 1e-12;

/// formatNumber() writes 10ⁿ plainly for n from kMinPlainExponent up to, but
/// not including, kMaxPlainExponent (more if the digits asked for reach further).
constexpr int kMinPlainExponent = -4;
constexpr int kMaxPlainExponent = 6;

/// Replaces a leading ASCII hyphen with a typographic minus.
std::string withTypographicMinus(std::string text) {
    if (!text.empty() && text.front() == '-') text.replace(0, 1, kMinus);
    return text;
}

/// `1.50` → `1.5`, `2.00` → `2`; `100` stays.
std::string withoutTrailingZeros(std::string text) {
    if (!text.contains('.')) return text;
    text.erase(text.find_last_not_of('0') + 1);
    if (text.back() == '.') text.pop_back();
    return text;
}

}  // namespace

int find_decimal_exponent(double value) {
    return static_cast<int>(std::floor(std::log10(std::abs(value)) + 1e-9));
}

std::string formatFixed(double value, int decimals) {
    return withTypographicMinus(std::format("{:.{}f}", value, decimals));
}

std::string formatScientific(double value, int decimals) {
    const std::string text = std::format("{:.{}e}", value, decimals);  // -1.250e+08
    const std::size_t e = text.find('e');
    if (e == std::string::npos) return withTypographicMinus(text);  // inf, nan

    const std::string factor = withoutTrailingZeros(text.substr(0, e));
    const int exponent = std::stoi(text.substr(e + 1));
    const std::string power = "10" + toSuperscript(std::to_string(exponent)).value_or("");
    if (factor == "1") return power;
    if (factor == "-1") return withTypographicMinus("-" + power);
    return withTypographicMinus(factor + "·" + power);
}

std::string formatNumber(double value, int significantDigits) {
    if (std::abs(value) < kZero) return "0";
    if (!std::isfinite(value)) return withTypographicMinus(std::format("{}", value));

    const int exponent = find_decimal_exponent(value);
    if (exponent < kMinPlainExponent || exponent >= std::max(kMaxPlainExponent, significantDigits)) {
        return formatScientific(value, significantDigits - 1);
    }
    const int decimals = std::max(0, significantDigits - 1 - exponent);
    return withTypographicMinus(withoutTrailingZeros(std::format("{:.{}f}", value, decimals)));
}

int choose_significant_digits(double value, double resolution) {
    constexpr int kFewest = 4;
    constexpr int kMost = 15;
    if (value == 0.0 || !std::isfinite(value) || !std::isfinite(resolution) || resolution <= 0.0) return kFewest;
    return std::clamp(find_decimal_exponent(value) - find_decimal_exponent(resolution) + 1, kFewest,
                      kMost);
}

}  // namespace gc::math
