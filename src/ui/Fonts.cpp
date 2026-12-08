#include "ui/Fonts.hpp"

#include <imgui-SFML.h>
#include <imgui.h>

#include <stdexcept>

namespace gc::ui {
namespace {

// Glyph ranges are zero-terminated pairs of code points. ImGui keeps
// pointers to them, so they must outlive the font atlas.

constexpr ImWchar kTextRanges[] = {
    0x0020, 0x00FF,  // Basic Latin + Latin-1 (×, ·, ², î)
    0x0100, 0x017F,  // Latin Extended-A (ĵ)
    0x2000, 0x206F,  // General Punctuation (thin space, –, …)
    0x2070, 0x209F,  // Superscripts and Subscripts
    0x2190, 0x21FF,  // Arrows (↔)
    0x2200, 0x22FF,  // Mathematical Operators (−)
    0,
};

constexpr ImWchar kMathRanges[] = {
    0x0020, 0x00FF,    // Basic Latin + Latin-1
    0x02B0, 0x02FF,    // Spacing Modifier Letters (ˣ)
    0x0370, 0x03FF,    // Greek (π, τ)
    0x2000, 0x206F,    // General Punctuation
    0x2070, 0x209F,    // Superscripts and Subscripts (², ₁₀)
    0x2100, 0x214F,    // Letterlike Symbols (ℎ)
    0x2190, 0x21FF,    // Arrows
    0x2200, 0x22FF,    // Mathematical Operators (−, √, ≤)
    0x1D400, 0x1D7FF,  // Mathematical Alphanumeric Symbols (𝑥, 𝑦)
    0,
};

ImFont* addFont(const std::filesystem::path& file, float size, const ImWchar* ranges) {
    // Large (high-DPI) sizes are already sharp; oversampling only pays off
    // for small glyphs and would make the atlas needlessly big.
    const bool small = size < 20.0f;
    if (!std::filesystem::exists(file)) {
        throw std::runtime_error("Font not found: " + file.string());
    }

    ImFontConfig config;
    config.OversampleH = small ? 3 : 1;
    config.OversampleV = small ? 2 : 1;

    ImFont* font = ImGui::GetIO().Fonts->AddFontFromFileTTF(file.string().c_str(), size, &config, ranges);
    if (font == nullptr) {
        throw std::runtime_error("Cannot load font: " + file.string());
    }
    return font;
}

}  // namespace

Fonts loadFonts(const std::filesystem::path& fontDirectory, float pixelScale) {
    const auto regular = fontDirectory / "Inter-Regular.ttf";
    const auto semibold = fontDirectory / "Inter-SemiBold.ttf";
    const auto math = fontDirectory / "STIXTwoMath-Regular.ttf";

    ImGui::GetIO().Fonts->Clear();

    Fonts fonts;
    const float s = pixelScale;
    fonts.body = addFont(regular, 16.0f * s, kTextRanges);  // first font = ImGui default
    fonts.bold = addFont(semibold, 16.0f * s, kTextRanges);
    fonts.title = addFont(semibold, 22.0f * s, kTextRanges);
    fonts.math = addFont(math, 24.0f * s, kMathRanges);
    fonts.mathSmall = addFont(math, 19.0f * s, kMathRanges);

    if (!ImGui::SFML::UpdateFontTexture()) {
        throw std::runtime_error("Cannot upload the font atlas to the GPU");
    }
    return fonts;
}

}  // namespace gc::ui
