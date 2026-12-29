#include "ui/widgets/Containers.hpp"

#include "ui/Theme.hpp"
#include "ui/widgets/Context.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <iterator>

namespace gc::ui {
namespace {

constexpr ImGuiWindowFlags island_flags =
    ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
    ImGuiWindowFlags_NoBringToFrontOnFocus |
    ImGuiWindowFlags_NoFocusOnAppearing;  // it would end a drag in progress elsewhere

constexpr ImGuiChildFlags card_flags =
    ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding;

/// Padding inside a card, in logical points.
constexpr float card_padding_x = 14.0f;
constexpr float card_padding_y = 12.0f;

/// Width of a card's colored strip, in logical points.
constexpr float card_accent_width = 4.0f;

/// How far left of the scrollbar (logical points) the cursor already
/// counts as "at the scrollbar", and how long it takes to fade in or out.
constexpr float scrollbar_reach = 10.0f;
constexpr float scrollbar_fade_seconds = 0.15f;

/// The scrollbar's distance from the content, and how far the scroll area
/// reaches past the content into the window's right padding.
constexpr float scrollbar_gap = 6.0f;
constexpr float scrollbar_outset = 12.0f;

void draw_shadow(const sf::FloatRect& bounds, float rounding, float alpha);

}  // namespace

// --- Island ------------------------------------------------------------------

Island::Island(std::string_view id, const IslandOptions& options) {
    const ImGuiViewport* screen = ImGui::GetMainViewport();
    const sf::FloatRect& bounds = options.bounds;
    ImGui::SetNextWindowPos({screen->Pos.x + bounds.position.x, screen->Pos.y + bounds.position.y});
    ImGui::SetNextWindowSize({bounds.size.x, bounds.size.y});
    if (options.lock_content_width) {
        const float padding =
            options.padding ? to_pixels(options.padding->x) : ImGui::GetStyle().WindowPadding.x;
        ImGui::SetNextWindowContentSize({bounds.size.x - 2.0f * padding, 0.0f});
    }
    m_alpha.alpha(options.alpha);
    if (options.shadow) draw_shadow(bounds, to_pixels(options.rounding), options.alpha);

    Style window;
    if (options.padding) window.padding(options.padding->x, options.padding->y);
    if (options.rounding > 0.0f) window.rounding(options.rounding);
    if (options.translucent) {
        window.color(ImGuiCol_WindowBg, ui::colors().island_background)
            .color(ImGuiCol_Border, ui::colors().island_border)
            .border_pixels(1.0f);  // a hairline: one physical pixel
    }

    const std::string window_name(id);
    ImGui::Begin(window_name.c_str(), nullptr,
                 island_flags | (options.scrollbar ? 0 : ImGuiWindowFlags_NoScrollbar));
    window.restore();  // the window has taken it; its tooltips must not
}

Island::~Island() { ImGui::End(); }

// --- Card --------------------------------------------------------------------

Card::Card(std::string_view id, const CardOptions& options) : m_options(options) {
    const Style padding = Style().padding(card_padding_x, card_padding_y);
    const std::string window_name(id);
    ImGui::BeginChild(window_name.c_str(), {0.0f, 0.0f}, card_flags);
}

Card::~Card() {
    draw_accent();
    ImGui::EndChild();
}

void Card::draw_accent() const {
    if (!m_options.accent) return;

    // Drawn from inside the card: ImGui renders child windows on top of
    // their parent, so a strip drawn by the parent would be hidden.
    const ImVec2 min = ImGui::GetWindowPos();
    const ImVec2 max{min.x + to_pixels(card_accent_width), min.y + ImGui::GetWindowSize().y};

    // Clipped to the strip and to the list the card is in: the card's own
    // clip rectangle excludes its padding, where the strip is, but a card
    // scrolled partly out of the list must not draw it over the header.
    ImVec2 clip_min = min;
    ImVec2 clip_max = max;
    if (const ImGuiWindow* parent_window = ImGui::GetCurrentWindow()->ParentWindow) {
        clip_min = ImMax(clip_min, parent_window->InnerClipRect.Min);
        clip_max = ImMin(clip_max, parent_window->InnerClipRect.Max);
    }
    if (clip_min.x >= clip_max.x || clip_min.y >= clip_max.y) return;  // scrolled out entirely

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    draw_list->PushClipRect(clip_min, clip_max, false);
    draw_list->AddRectFilled(min, max, ui::to_im_u32(*m_options.accent, m_options.accent_alpha),
                             ImGui::GetStyle().ChildRounding, ImDrawFlags_RoundCornersLeft);
    draw_list->PopClipRect();
}

// --- ScrollArea --------------------------------------------------------------

ScrollArea::ScrollArea(std::string_view id, ScrollState& state, float height_pixels)
    : m_state(state) {
    // The scrollbar is drawn inside BeginChild, in these colours: faded by
    // how visible it currently is.
    Style style;
    for (const ImGuiCol part : {ImGuiCol_ScrollbarGrab, ImGuiCol_ScrollbarGrabHovered,
                                ImGuiCol_ScrollbarGrabActive, ImGuiCol_ScrollbarBg}) {
        ImVec4 color = ImGui::GetStyle().Colors[part];
        color.w *= m_state.scrollbar_alpha;
        style.color(part, color);
    }

    // Reaches into the window's right padding and pads its own content by
    // the gap on both sides, starting that much further left, so the
    // content stays aligned with what is above it.
    const float gap = to_pixels(scrollbar_gap);
    // The content keeps the width of what is above it whether or not the
    // scrollbar shows (it lives in the outset): opening a section that makes
    // the list scroll, or a taller window that makes it stop, leaves every
    // field and button exactly as wide as before.
    const float content_width = ImGui::GetContentRegionAvail().x;
    ImGui::SetNextWindowContentSize({content_width, 0.0f});
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() - gap);
    style.style_variable(ImGuiStyleVar_WindowPadding, ImVec2{gap, 0.0f});
    const std::string window_name(id);
    ImGui::BeginChild(window_name.c_str(),
                      {content_width + 2.0f * gap + to_pixels(scrollbar_outset), height_pixels},
                      ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse);
    style.restore();

    update_scrollbar_visibility();
    scroll_smoothly();
}

ScrollArea::~ScrollArea() { ImGui::EndChild(); }

void ScrollArea::update_scrollbar_visibility() {
    // Shown while the cursor is over the scrollbar's strip (a little wider
    // than the bar, so it is easy to reach) or while it is dragged.
    const ImGuiIO& io = ImGui::GetIO();
    const ImVec2 position = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    const float right = position.x + size.x;
    const float zone_left = right - ImGui::GetStyle().ScrollbarSize - to_pixels(scrollbar_reach);
    const bool is_mouse_near = ImGui::GetScrollMaxY() > 0.0f && io.MousePos.x >= zone_left &&
                               io.MousePos.x <= right + to_pixels(2.0f) &&
                               io.MousePos.y >= position.y && io.MousePos.y <= position.y + size.y;
    const bool is_dragging =
        ImGui::GetActiveID() != 0 &&
        ImGui::GetActiveID() == ImGui::GetWindowScrollbarID(ImGui::GetCurrentWindow(), ImGuiAxis_Y);

    const float fade_step = io.DeltaTime / scrollbar_fade_seconds;
    m_state.scrollbar_alpha = std::clamp(
        m_state.scrollbar_alpha + ((is_mouse_near || is_dragging) ? fade_step : -fade_step), 0.0f,
        1.0f);
}

void ScrollArea::scroll_smoothly() {
    // ImGui's own wheel scrolling is off for this area. The wheel moves a
    // target; the view covers 1 − e^(−dt/τ) of the way to it each frame, so
    // a notch glides instead of jumping and a trackpad's stream of small
    // deltas stays fluid.
    const ImGuiIO& io = ImGui::GetIO();
    const float current_scroll = ImGui::GetScrollY();

    // Moved by something else — the scrollbar, or keyboard focus bringing
    // a field into view: continue from there.
    if (m_state.last_applied_scroll &&
        std::abs(current_scroll - *m_state.last_applied_scroll) > 0.5f)
        m_state.target_scroll = current_scroll;

    if (io.MouseWheel != 0.0f && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows)) {
        // The same distance per notch as ImGui's own scrolling.
        m_state.target_scroll -= io.MouseWheel * 5.0f * ImGui::GetFontSize();
    }
    m_state.target_scroll = std::clamp(m_state.target_scroll, 0.0f, ImGui::GetScrollMaxY());

    const auto scroll_fraction =
        static_cast<float>(1.0 - std::exp(-static_cast<double>(io.DeltaTime) / scroll_seconds));
    float next_scroll = current_scroll + (m_state.target_scroll - current_scroll) * scroll_fraction;
    if (std::abs(m_state.target_scroll - next_scroll) < 0.5f) next_scroll = m_state.target_scroll;
    if (next_scroll != current_scroll) ImGui::SetScrollY(next_scroll);
    m_state.last_applied_scroll = next_scroll;
}

namespace {

/// A soft drop shadow: rounded rectangles growing outwards, each fainter.
/// Drawn on ImGui's background list — above the plot, below every window.
void draw_shadow(const sf::FloatRect& bounds, float rounding, float alpha) {
    ImDrawList* draw_list = ImGui::GetBackgroundDrawList();
    constexpr int layers = 10;
    for (int layer = layers; layer >= 1; --layer) {
        const float spread = to_pixels(1.6f) * static_cast<float>(layer);
        const float layer_alpha = alpha * 0.022f * static_cast<float>(layers - layer + 1) / layers;
        const ImVec2 min{bounds.position.x - spread, bounds.position.y - spread + to_pixels(3.0f)};
        const ImVec2 max{bounds.position.x + bounds.size.x + spread,
                         bounds.position.y + bounds.size.y + spread + to_pixels(3.0f)};
        draw_list->AddRectFilled(min, max, ImGui::GetColorU32({0.10f, 0.12f, 0.20f, layer_alpha}),
                                 rounding + spread);
    }
}

}  // namespace
}  // namespace gc::ui
