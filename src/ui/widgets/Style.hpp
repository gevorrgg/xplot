#pragma once

/// @file Style.hpp
/// @brief Scoped changes to ImGui's style: no manual Push/Pop pairs.

#include <imgui.h>

#include <utility>

namespace gc::ui {

/// A set of style changes that lasts until the object goes out of scope:
///
/// @code
/// const Style style = Style().padding(14, 12).rounding(9).text(colors().textMuted);
/// ImGui::Begin(...);  // uses the style
/// // restored at the closing brace, or earlier with style.restore()
/// @endcode
///
/// Lengths are in logical points unless the name says pixels. Bind the
/// result to a variable: a bare `Style().padding(…);` statement restores
/// the style at the semicolon.
class [[nodiscard]] Style {
public:
    Style() = default;
    /// Takes over the changes; @p other no longer restores anything.
    Style(Style&& other) noexcept;
    Style(const Style&) = delete;
    Style& operator=(const Style&) = delete;
    Style& operator=(Style&&) = delete;
    ~Style() { restore(); }

    // --- Geometry (logical points) ------------------------------------------
    /// Padding inside windows, child windows and tooltips.
    Style& padding(float x, float y) & { return var(ImGuiStyleVar_WindowPadding, px2(x, y)); }
    /// Padding inside buttons and fields.
    Style& framePadding(float x, float y) & { return var(ImGuiStyleVar_FramePadding, px2(x, y)); }
    /// Gap between neighbouring widgets.
    Style& itemSpacing(float x, float y) & { return var(ImGuiStyleVar_ItemSpacing, px2(x, y)); }
    /// Corner radius of windows.
    Style& rounding(float radius) & { return var(ImGuiStyleVar_WindowRounding, px1(radius)); }
    /// Corner radius of buttons and fields.
    Style& frameRounding(float radius) & { return var(ImGuiStyleVar_FrameRounding, px1(radius)); }
    /// Window border width in physical pixels (1 = a hairline).
    Style& borderPixels(float width) & { return var(ImGuiStyleVar_WindowBorderSize, width); }
    /// Opacity of everything drawn, 0 … 1.
    Style& alpha(float alpha) & { return var(ImGuiStyleVar_Alpha, alpha); }

    // --- Colors and font ----------------------------------------------------
    /// The color of one @p part of the interface.
    Style& color(ImGuiCol part, const ImVec4& color) &;
    /// The color of text.
    Style& text(const ImVec4& color) & { return this->color(ImGuiCol_Text, color); }
    /// The font of everything drawn.
    Style& font(ImFont* font) &;

    /// @name Raw style variables
    /// @{

    /// Any other ImGui style variable; values in pixels, as ImGui takes them.
    Style& var(ImGuiStyleVar variable, float value) &;
    Style& var(ImGuiStyleVar variable, const ImVec2& value) &;
    /// @}

    /// @name On a temporary
    /// @{

    /// The same on a temporary, so a chain can initialise a variable.
    Style&& padding(float x, float y) && { return std::move(padding(x, y)); }
    Style&& framePadding(float x, float y) && { return std::move(framePadding(x, y)); }
    Style&& itemSpacing(float x, float y) && { return std::move(itemSpacing(x, y)); }
    Style&& rounding(float radius) && { return std::move(rounding(radius)); }
    Style&& frameRounding(float radius) && { return std::move(frameRounding(radius)); }
    Style&& borderPixels(float width) && { return std::move(borderPixels(width)); }
    Style&& alpha(float value) && { return std::move(alpha(value)); }
    Style&& color(ImGuiCol part, const ImVec4& value) && { return std::move(color(part, value)); }
    Style&& text(const ImVec4& value) && { return std::move(text(value)); }
    Style&& font(ImFont* value) && { return std::move(font(value)); }
    Style&& var(ImGuiStyleVar variable, float value) && { return std::move(var(variable, value)); }
    Style&& var(ImGuiStyleVar variable, const ImVec2& value) && { return std::move(var(variable, value)); }
    /// @}

    /// Restores the style now instead of at the end of the scope — e.g. right
    /// after ImGui::Begin(), so a window's style does not reach its tooltips.
    void restore();

private:
    [[nodiscard]] static float px1(float points);
    [[nodiscard]] static ImVec2 px2(float x, float y);

    int m_vars = 0;
    int m_colors = 0;
    int m_fonts = 0;
};

}  // namespace gc::ui
