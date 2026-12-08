#include "ui/Theme.hpp"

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

}  // namespace

void applyTheme(float pixelScale) {
    ImGuiStyle& style = ImGui::GetStyle();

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

    ImVec4* c = style.Colors;
    c[ImGuiCol_Text] = palette::kText;
    c[ImGuiCol_TextDisabled] = palette::kTextMuted;
    c[ImGuiCol_WindowBg] = rgb(255, 255, 255);
    c[ImGuiCol_ChildBg] = rgb(248, 249, 251);
    c[ImGuiCol_PopupBg] = rgb(255, 255, 255);
    c[ImGuiCol_Border] = palette::kBorder;
    c[ImGuiCol_BorderShadow] = rgb(0, 0, 0, 0.0f);

    c[ImGuiCol_FrameBg] = rgb(255, 255, 255);
    c[ImGuiCol_FrameBgHovered] = rgb(250, 250, 253);
    c[ImGuiCol_FrameBgActive] = rgb(255, 255, 255);

    c[ImGuiCol_Button] = rgb(240, 241, 246);
    c[ImGuiCol_ButtonHovered] = rgb(228, 230, 240);
    c[ImGuiCol_ButtonActive] = rgb(214, 218, 232);

    c[ImGuiCol_Header] = rgb(240, 241, 246);
    c[ImGuiCol_HeaderHovered] = rgb(230, 232, 242);
    c[ImGuiCol_HeaderActive] = rgb(220, 223, 236);

    c[ImGuiCol_Separator] = palette::kBorder;
    c[ImGuiCol_SeparatorHovered] = withAlpha(palette::kAccent, 0.6f);
    c[ImGuiCol_SeparatorActive] = palette::kAccent;

    c[ImGuiCol_ScrollbarBg] = rgb(0, 0, 0, 0.0f);
    c[ImGuiCol_ScrollbarGrab] = rgb(210, 213, 222);
    c[ImGuiCol_ScrollbarGrabHovered] = rgb(190, 194, 206);
    c[ImGuiCol_ScrollbarGrabActive] = rgb(170, 175, 190);

    c[ImGuiCol_CheckMark] = palette::kAccent;
    c[ImGuiCol_SliderGrab] = palette::kAccent;
    c[ImGuiCol_SliderGrabActive] = palette::kAccent;
    c[ImGuiCol_TextSelectedBg] = withAlpha(palette::kAccent, 0.22f);
    c[ImGuiCol_NavCursor] = palette::kAccent;
    c[ImGuiCol_ResizeGrip] = rgb(0, 0, 0, 0.0f);
    c[ImGuiCol_ResizeGripHovered] = rgb(0, 0, 0, 0.0f);
    c[ImGuiCol_ResizeGripActive] = rgb(0, 0, 0, 0.0f);

    c[ImGuiCol_TableHeaderBg] = rgb(240, 241, 246);
    c[ImGuiCol_TableBorderLight] = palette::kBorder;
    c[ImGuiCol_TableBorderStrong] = palette::kBorder;

    style.ScaleAllSizes(pixelScale);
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
