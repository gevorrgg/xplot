#include "ui/Theme.hpp"

#include "plot/Palette.hpp"

namespace gc::ui {
namespace {

constexpr ImVec4 rgb(int r, int g, int b, float a = 1.0f) {
    return {static_cast<float>(r) / 255.0f, static_cast<float>(g) / 255.0f,
            static_cast<float>(b) / 255.0f, a};
}

ImVec4 withAlpha(ImVec4 color, float alpha) {
    color.w = alpha;
    return color;
}

constexpr UiColors kLight{
    .is_dark = false,
    .text = {0.13f, 0.14f, 0.18f, 1.0f},
    .textMuted = {0.50f, 0.52f, 0.59f, 1.0f},
    .textFaint = {0.70f, 0.71f, 0.76f, 1.0f},
    .islandBackground = {1.0f, 1.0f, 1.0f, 0.88f},
    .islandBorder = {0.0f, 0.0f, 0.0f, 0.10f},
    .error = {0.80f, 0.20f, 0.20f, 1.0f},
    .accent = {0.31f, 0.27f, 0.90f, 1.0f},
    .border = {0.89f, 0.90f, 0.93f, 1.0f},
};

constexpr UiColors kDark{
    .is_dark = true,
    .text = {0.91f, 0.92f, 0.95f, 1.0f},
    .textMuted = {0.60f, 0.62f, 0.68f, 1.0f},
    .textFaint = {0.40f, 0.42f, 0.48f, 1.0f},
    .islandBackground = {0.12f, 0.13f, 0.15f, 0.90f},
    .islandBorder = {1.0f, 1.0f, 1.0f, 0.10f},
    .error = {0.96f, 0.45f, 0.42f, 1.0f},
    .accent = {0.56f, 0.53f, 1.0f, 1.0f},
    .border = {0.23f, 0.24f, 0.29f, 1.0f},
};

const UiColors* g_colors = &kLight;

}  // namespace

const UiColors& colors() { return *g_colors; }

sf::Color displayColor(sf::Color graphColor) {
    return plot::adaptToBackground(graphColor, g_colors->is_dark);
}

void applyTheme(float pixelScale) {
    ImGuiStyle& style = ImGui::GetStyle();
    style = ImGuiStyle();  // ScaleAllSizes() multiplies: start from unscaled sizes

    // Geometry: generous padding, soft corners, thin borders.
    style.WindowPadding = {20.0f, 20.0f};
    style.FramePadding = {10.0f, 7.0f};
    style.ItemSpacing = {8.0f, 8.0f};
    style.ItemInnerSpacing = {6.0f, 6.0f};
    style.ScrollbarSize = 10.0f;

    style.WindowRounding = 0.0f;
    style.ChildRounding = 10.0f;
    style.FrameRounding = 8.0f;
    style.PopupRounding = 10.0f;
    style.GrabRounding = 6.0f;
    style.ScrollbarRounding = 8.0f;

    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;
    style.PopupBorderSize = 1.0f;
    style.SeparatorTextBorderSize = 1.0f;
    style.SeparatorTextPadding = {0.0f, 4.0f};

    setDarkTheme(g_colors->is_dark);

    style.ScaleAllSizes(pixelScale);
}

void setDarkTheme(bool is_dark) {
    g_colors = is_dark ? &kDark : &kLight;
    const UiColors& ui = *g_colors;
    // Light value, dark value.
    const auto pick = [is_dark](ImVec4 light, ImVec4 darkValue) {
        return is_dark ? darkValue : light;
    };

    ImVec4* c = ImGui::GetStyle().Colors;
    c[ImGuiCol_Text] = ui.text;
    c[ImGuiCol_TextDisabled] = ui.textMuted;
    c[ImGuiCol_WindowBg] = pick(rgb(255, 255, 255), rgb(30, 31, 36));
    c[ImGuiCol_ChildBg] = pick(rgb(248, 249, 251), rgb(37, 38, 44));
    c[ImGuiCol_PopupBg] = pick(rgb(255, 255, 255), rgb(34, 35, 41));
    c[ImGuiCol_Border] = ui.border;
    c[ImGuiCol_BorderShadow] = rgb(0, 0, 0, 0.0f);

    c[ImGuiCol_FrameBg] = pick(rgb(255, 255, 255), rgb(24, 25, 30));
    c[ImGuiCol_FrameBgHovered] = pick(rgb(250, 250, 253), rgb(28, 29, 35));
    c[ImGuiCol_FrameBgActive] = pick(rgb(255, 255, 255), rgb(24, 25, 30));

    c[ImGuiCol_Button] = pick(rgb(240, 241, 246), rgb(48, 50, 58));
    c[ImGuiCol_ButtonHovered] = pick(rgb(228, 230, 240), rgb(58, 60, 70));
    c[ImGuiCol_ButtonActive] = pick(rgb(214, 218, 232), rgb(68, 71, 82));

    c[ImGuiCol_Header] = pick(rgb(240, 241, 246), rgb(48, 50, 58));
    c[ImGuiCol_HeaderHovered] = pick(rgb(230, 232, 242), rgb(56, 58, 68));
    c[ImGuiCol_HeaderActive] = pick(rgb(220, 223, 236), rgb(64, 67, 78));

    c[ImGuiCol_Separator] = ui.border;
    c[ImGuiCol_SeparatorHovered] = withAlpha(ui.accent, 0.6f);
    c[ImGuiCol_SeparatorActive] = ui.accent;

    c[ImGuiCol_ScrollbarBg] = rgb(0, 0, 0, 0.0f);
    c[ImGuiCol_ScrollbarGrab] = pick(rgb(210, 213, 222), rgb(70, 73, 84));
    c[ImGuiCol_ScrollbarGrabHovered] = pick(rgb(190, 194, 206), rgb(90, 93, 106));
    c[ImGuiCol_ScrollbarGrabActive] = pick(rgb(170, 175, 190), rgb(110, 114, 128));

    c[ImGuiCol_CheckMark] = ui.accent;
    c[ImGuiCol_SliderGrab] = ui.accent;
    c[ImGuiCol_SliderGrabActive] = ui.accent;
    c[ImGuiCol_TextSelectedBg] = withAlpha(ui.accent, is_dark ? 0.35f : 0.22f);
    c[ImGuiCol_NavCursor] = ui.accent;
    c[ImGuiCol_ResizeGrip] = rgb(0, 0, 0, 0.0f);
    c[ImGuiCol_ResizeGripHovered] = rgb(0, 0, 0, 0.0f);
    c[ImGuiCol_ResizeGripActive] = rgb(0, 0, 0, 0.0f);

    c[ImGuiCol_TableHeaderBg] = pick(rgb(240, 241, 246), rgb(48, 50, 58));
    c[ImGuiCol_TableBorderLight] = ui.border;
    c[ImGuiCol_TableBorderStrong] = ui.border;
}

ImU32 toImU32(sf::Color color, float alpha) {
    return IM_COL32(color.r, color.g, color.b, static_cast<int>(static_cast<float>(color.a) * alpha));
}

ImVec4 toImVec4(sf::Color color) {
    return rgb(color.r, color.g, color.b, static_cast<float>(color.a) / 255.0f);
}

sf::Color toSfColor(const ImVec4& color) {
    const auto channel = [](float v) { return static_cast<std::uint8_t>(v * 255.0f + 0.5f); };
    return {channel(color.x), channel(color.y), channel(color.z), channel(color.w)};
}

}  // namespace gc::ui
