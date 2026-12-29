#include "plot/Palette.hpp"

#include <algorithm>
#include <cmath>

namespace gc::plot {
namespace {

/// HSL lightness that colors on a dark background are lifted to.
constexpr double kDarkMinimumLightness = 0.64;

}  // namespace

sf::Color adaptToBackground(sf::Color color, bool is_dark) {
    if (!is_dark) return color;
    const double r = color.r / 255.0, g = color.g / 255.0, b = color.b / 255.0;
    const double high = std::max({r, g, b});
    const double low = std::min({r, g, b});
    const double lightness = (high + low) / 2.0;
    if (lightness >= kDarkMinimumLightness) return color;

    // Keep hue and saturation, raise the lightness.
    const double chroma = high - low;
    const double saturation = chroma == 0.0 ? 0.0 : chroma / (1.0 - std::abs(2.0 * lightness - 1.0));
    double hue = 0.0;  // in sixths of a turn
    if (chroma > 0.0) {
        if (high == r) hue = std::fmod((g - b) / chroma + 6.0, 6.0);
        else if (high == g) hue = (b - r) / chroma + 2.0;
        else hue = (r - g) / chroma + 4.0;
    }
    const double l = kDarkMinimumLightness;
    const double c = (1.0 - std::abs(2.0 * l - 1.0)) * saturation;
    const double x = c * (1.0 - std::abs(std::fmod(hue, 2.0) - 1.0));
    double rgb[3] = {0.0, 0.0, 0.0};
    switch (static_cast<int>(hue) % 6) {
        case 0: rgb[0] = c; rgb[1] = x; break;
        case 1: rgb[0] = x; rgb[1] = c; break;
        case 2: rgb[1] = c; rgb[2] = x; break;
        case 3: rgb[1] = x; rgb[2] = c; break;
        case 4: rgb[0] = x; rgb[2] = c; break;
        default: rgb[0] = c; rgb[2] = x; break;
    }
    const double m = l - c / 2.0;
    const auto channel = [&](double v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v + m, 0.0, 1.0) * 255.0)); };
    return {channel(rgb[0]), channel(rgb[1]), channel(rgb[2]), color.a};
}

}  // namespace gc::plot
