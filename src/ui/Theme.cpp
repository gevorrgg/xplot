#include "ui/Theme.hpp"

#include "plot/Palette.hpp"

namespace gc::ui {
namespace {

constexpr ImVec4 make_color(int red, int green, int blue, float alpha = 1.0f) {
    return {static_cast<float>(red) / 255.0f, static_cast<float>(green) / 255.0f,
            static_cast<float>(blue) / 255.0f, alpha};
}

constexpr UiColors light{
    .is_dark = false,
    .text = {0.13f, 0.14f, 0.18f, 1.0f},
    .text_muted = {0.50f, 0.52f, 0.59f, 1.0f},
    .text_faint = {0.70f, 0.71f, 0.76f, 1.0f},
    .island_background = {1.0f, 1.0f, 1.0f, 0.88f},
    .island_border = {0.0f, 0.0f, 0.0f, 0.10f},
    .error = {0.80f, 0.20f, 0.20f, 1.0f},
    .accent = {0.31f, 0.27f, 0.90f, 1.0f},
    .border = {0.89f, 0.90f, 0.93f, 1.0f},
};

constexpr UiColors dark{
    .is_dark = true,
    .text = {0.91f, 0.92f, 0.95f, 1.0f},
    .text_muted = {0.60f, 0.62f, 0.68f, 1.0f},
    .text_faint = {0.40f, 0.42f, 0.48f, 1.0f},
    .island_background = {0.12f, 0.13f, 0.15f, 0.90f},
    .island_border = {1.0f, 1.0f, 1.0f, 0.10f},
    .error = {0.96f, 0.45f, 0.42f, 1.0f},
    .accent = {0.56f, 0.53f, 1.0f, 1.0f},
    .border = {0.23f, 0.24f, 0.29f, 1.0f},
};

const UiColors* g_colors = &light;

ImVec4 with_alpha(ImVec4 color, float alpha);

}  // namespace

void apply_theme(float pixel_scale) {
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

    set_dark_theme(g_colors->is_dark);

    style.ScaleAllSizes(pixel_scale);
}

void set_dark_theme(bool is_dark) {
    g_colors = is_dark ? &dark : &light;
    const UiColors& ui_colors = *g_colors;
    // Light value, dark value.
    const auto choose_for_theme = [is_dark](ImVec4 light_color, ImVec4 dark_color) {
        return is_dark ? dark_color : light_color;
    };

    ImVec4* style_colors = ImGui::GetStyle().Colors;
    style_colors[ImGuiCol_Text] = ui_colors.text;
    style_colors[ImGuiCol_TextDisabled] = ui_colors.text_muted;
    style_colors[ImGuiCol_WindowBg] =
        choose_for_theme(make_color(255, 255, 255), make_color(30, 31, 36));
    style_colors[ImGuiCol_ChildBg] =
        choose_for_theme(make_color(248, 249, 251), make_color(37, 38, 44));
    style_colors[ImGuiCol_PopupBg] =
        choose_for_theme(make_color(255, 255, 255), make_color(34, 35, 41));
    style_colors[ImGuiCol_Border] = ui_colors.border;
    style_colors[ImGuiCol_BorderShadow] = make_color(0, 0, 0, 0.0f);

    style_colors[ImGuiCol_FrameBg] =
        choose_for_theme(make_color(255, 255, 255), make_color(24, 25, 30));
    style_colors[ImGuiCol_FrameBgHovered] =
        choose_for_theme(make_color(250, 250, 253), make_color(28, 29, 35));
    style_colors[ImGuiCol_FrameBgActive] =
        choose_for_theme(make_color(255, 255, 255), make_color(24, 25, 30));

    style_colors[ImGuiCol_Button] =
        choose_for_theme(make_color(240, 241, 246), make_color(48, 50, 58));
    style_colors[ImGuiCol_ButtonHovered] =
        choose_for_theme(make_color(228, 230, 240), make_color(58, 60, 70));
    style_colors[ImGuiCol_ButtonActive] =
        choose_for_theme(make_color(214, 218, 232), make_color(68, 71, 82));

    style_colors[ImGuiCol_Header] =
        choose_for_theme(make_color(240, 241, 246), make_color(48, 50, 58));
    style_colors[ImGuiCol_HeaderHovered] =
        choose_for_theme(make_color(230, 232, 242), make_color(56, 58, 68));
    style_colors[ImGuiCol_HeaderActive] =
        choose_for_theme(make_color(220, 223, 236), make_color(64, 67, 78));

    style_colors[ImGuiCol_Separator] = ui_colors.border;
    style_colors[ImGuiCol_SeparatorHovered] = with_alpha(ui_colors.accent, 0.6f);
    style_colors[ImGuiCol_SeparatorActive] = ui_colors.accent;

    style_colors[ImGuiCol_ScrollbarBg] = make_color(0, 0, 0, 0.0f);
    style_colors[ImGuiCol_ScrollbarGrab] =
        choose_for_theme(make_color(210, 213, 222), make_color(70, 73, 84));
    style_colors[ImGuiCol_ScrollbarGrabHovered] =
        choose_for_theme(make_color(190, 194, 206), make_color(90, 93, 106));
    style_colors[ImGuiCol_ScrollbarGrabActive] =
        choose_for_theme(make_color(170, 175, 190), make_color(110, 114, 128));

    style_colors[ImGuiCol_CheckMark] = ui_colors.accent;
    style_colors[ImGuiCol_SliderGrab] = ui_colors.accent;
    style_colors[ImGuiCol_SliderGrabActive] = ui_colors.accent;
    style_colors[ImGuiCol_TextSelectedBg] = with_alpha(ui_colors.accent, is_dark ? 0.35f : 0.22f);
    style_colors[ImGuiCol_NavCursor] = ui_colors.accent;
    style_colors[ImGuiCol_ResizeGrip] = make_color(0, 0, 0, 0.0f);
    style_colors[ImGuiCol_ResizeGripHovered] = make_color(0, 0, 0, 0.0f);
    style_colors[ImGuiCol_ResizeGripActive] = make_color(0, 0, 0, 0.0f);

    style_colors[ImGuiCol_TableHeaderBg] =
        choose_for_theme(make_color(240, 241, 246), make_color(48, 50, 58));
    style_colors[ImGuiCol_TableBorderLight] = ui_colors.border;
    style_colors[ImGuiCol_TableBorderStrong] = ui_colors.border;
}

ImU32 to_im_u32(sf::Color color, float alpha) {
    return IM_COL32(color.r, color.g, color.b, static_cast<int>(static_cast<float>(color.a) * alpha));
}

ImVec4 to_im_vec4(sf::Color color) {
    return make_color(color.r, color.g, color.b, static_cast<float>(color.a) / 255.0f);
}

sf::Color to_sf_color(const ImVec4& color) {
    const auto channel = [](float intensity) {
        return static_cast<std::uint8_t>(intensity * 255.0f + 0.5f);
    };
    return {channel(color.x), channel(color.y), channel(color.z), channel(color.w)};
}

const UiColors& colors() {
    return *g_colors;
}

sf::Color display_color(sf::Color graph_color) {
    return plot::adapt_to_background(graph_color, g_colors->is_dark);
}

namespace {

ImVec4 with_alpha(ImVec4 color, float alpha) {
    color.w = alpha;
    return color;
}

}  // namespace
}  // namespace gc::ui
