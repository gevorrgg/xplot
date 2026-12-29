#include "plot/Palette.hpp"

#include <algorithm>
#include <cmath>

namespace gc::plot {
namespace {

/// HSL lightness that colors on a dark background are lifted to.
constexpr double dark_minimum_lightness = 0.64;

}  // namespace

sf::Color adapt_to_background(sf::Color color, bool is_dark) {
    if (!is_dark) return color;
    const double red = color.r / 255.0, green = color.g / 255.0, blue = color.b / 255.0;
    const double max_channel = std::max({red, green, blue});
    const double min_channel = std::min({red, green, blue});
    const double lightness = (max_channel + min_channel) / 2.0;
    if (lightness >= dark_minimum_lightness) return color;

    // Keep hue and saturation, raise the lightness.
    const double chroma = max_channel - min_channel;
    const double saturation = chroma == 0.0 ? 0.0 : chroma / (1.0 - std::abs(2.0 * lightness - 1.0));
    double hue = 0.0;  // in sixths of a turn
    if (chroma > 0.0) {
        if (max_channel == red)
            hue = std::fmod((green - blue) / chroma + 6.0, 6.0);
        else if (max_channel == green)
            hue = (blue - red) / chroma + 2.0;
        else
            hue = (red - green) / chroma + 4.0;
    }
    const double new_lightness = dark_minimum_lightness;
    const double new_chroma = (1.0 - std::abs(2.0 * new_lightness - 1.0)) * saturation;
    const double secondary_chroma = new_chroma * (1.0 - std::abs(std::fmod(hue, 2.0) - 1.0));
    double channels[3] = {0.0, 0.0, 0.0};
    switch (static_cast<int>(hue) % 6) {
        case 0:
            channels[0] = new_chroma;
            channels[1] = secondary_chroma;
            break;
        case 1:
            channels[0] = secondary_chroma;
            channels[1] = new_chroma;
            break;
        case 2:
            channels[1] = new_chroma;
            channels[2] = secondary_chroma;
            break;
        case 3:
            channels[1] = secondary_chroma;
            channels[2] = new_chroma;
            break;
        case 4:
            channels[0] = secondary_chroma;
            channels[2] = new_chroma;
            break;
        default:
            channels[0] = new_chroma;
            channels[2] = secondary_chroma;
            break;
    }
    const double lightness_offset = new_lightness - new_chroma / 2.0;
    const auto channel = [&](double intensity) {
        return static_cast<std::uint8_t>(
            std::lround(std::clamp(intensity + lightness_offset, 0.0, 1.0) * 255.0));
    };
    return {channel(channels[0]), channel(channels[1]), channel(channels[2]), color.a};
}

}  // namespace gc::plot
