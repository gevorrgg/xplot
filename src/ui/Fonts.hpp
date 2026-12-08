#pragma once

/// @file Fonts.hpp
/// @brief Loading the ImGui fonts used by the interface.

#include <filesystem>

struct ImFont;

namespace gc::ui {

/// All fonts of the interface. Pointers are owned by ImGui's font atlas.
struct Fonts {
    ImFont* body = nullptr;      ///< Inter Regular — default UI text
    ImFont* bold = nullptr;      ///< Inter SemiBold — section headers
    ImFont* title = nullptr;     ///< Inter SemiBold, large — window title
    ImFont* math = nullptr;      ///< STIX Two Math — formula previews
    ImFont* mathSmall = nullptr; ///< STIX Two Math, small — example chips
};

/// Loads the fonts from @p fontDirectory into the current ImGui context and
/// uploads the atlas to the GPU. Must be called after ImGui::SFML::Init().
///
/// Glyphs are rasterised at @p pixelScale times their nominal size (e.g. 2×
/// on Retina / 4K), so text is drawn pixel-for-pixel instead of upscaled.
/// @throws std::runtime_error if a font file is missing or unreadable.
[[nodiscard]] Fonts loadFonts(const std::filesystem::path& fontDirectory, float pixelScale);

}  // namespace gc::ui
