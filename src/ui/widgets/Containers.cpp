#include "ui/widgets/Containers.hpp"

#include "ui/Theme.hpp"
#include "ui/widgets/Context.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <iterator>

namespace gc::ui {
namespace {

constexpr ImGuiWindowFlags kIslandFlags =
    ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
    ImGuiWindowFlags_NoBringToFrontOnFocus |
    ImGuiWindowFlags_NoFocusOnAppearing;  // it would end a drag in progress elsewhere

constexpr ImGuiChildFlags kCardFlags =
    ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding;

/// Padding inside a card, in logical points.
constexpr float kCardPaddingX = 14.0f;
constexpr float kCardPaddingY = 12.0f;

/// Width of a card's colored strip, in logical points.
constexpr float kCardAccentWidth = 4.0f;

/// How far left of the scrollbar (logical points) the cursor already
/// counts as "at the scrollbar", and how long it takes to fade in or out.
constexpr float kScrollbarReach = 10.0f;
constexpr float kScrollbarFadeSeconds = 0.15f;

/// The scrollbar's distance from the content, and how far the scroll area
/// reaches past the content into the window's right padding.
constexpr float kScrollbarGap = 6.0f;
constexpr float kScrollbarOutset = 12.0f;

/// A soft drop shadow: rounded rectangles growing outwards, each fainter.
/// Drawn on ImGui's background list — above the plot, below every window.
void drawShadow(const sf::FloatRect& bounds, float rounding, float alpha) {
    ImDrawList* drawList = ImGui::GetBackgroundDrawList();
    constexpr int kLayers = 10;
    for (int layer = kLayers; layer >= 1; --layer) {
        const float spread = to_pixels(1.6f) * static_cast<float>(layer);
        const float layerAlpha = alpha * 0.022f * static_cast<float>(kLayers - layer + 1) / kLayers;
        const ImVec2 min{bounds.position.x - spread, bounds.position.y - spread + to_pixels(3.0f)};
        const ImVec2 max{bounds.position.x + bounds.size.x + spread,
                         bounds.position.y + bounds.size.y + spread + to_pixels(3.0f)};
        drawList->AddRectFilled(min, max, ImGui::GetColorU32({0.10f, 0.12f, 0.20f, layerAlpha}),
                                rounding + spread);
    }
}

}  // namespace

// --- Island ------------------------------------------------------------------

Island::Island(std::string_view id, const IslandOptions& options) {
    const ImGuiViewport* screen = ImGui::GetMainViewport();
    const sf::FloatRect& bounds = options.bounds;
    ImGui::SetNextWindowPos({screen->Pos.x + bounds.position.x, screen->Pos.y + bounds.position.y});
    ImGui::SetNextWindowSize({bounds.size.x, bounds.size.y});
    if (options.lockContentWidth) {
        const float padding =
            options.padding ? to_pixels(options.padding->x) : ImGui::GetStyle().WindowPadding.x;
        ImGui::SetNextWindowContentSize({bounds.size.x - 2.0f * padding, 0.0f});
    }
    m_alpha.alpha(options.alpha);
    if (options.shadow) drawShadow(bounds, to_pixels(options.rounding), options.alpha);

    Style window;
    if (options.padding) window.padding(options.padding->x, options.padding->y);
    if (options.rounding > 0.0f) window.rounding(options.rounding);
    if (options.translucent) {
        window.color(ImGuiCol_WindowBg, colors().islandBackground)
            .color(ImGuiCol_Border, colors().islandBorder)
            .borderPixels(1.0f);  // a hairline: one physical pixel
    }

    const std::string window_name(id);
    ImGui::Begin(window_name.c_str(), nullptr,
                 kIslandFlags | (options.scrollbar ? 0 : ImGuiWindowFlags_NoScrollbar));
    window.restore();  // the window has taken it; its tooltips must not
}

Island::~Island() { ImGui::End(); }

// --- Card --------------------------------------------------------------------

Card::Card(std::string_view id, const CardOptions& options) : m_options(options) {
    const Style padding = Style().padding(kCardPaddingX, kCardPaddingY);
    const std::string window_name(id);
    ImGui::BeginChild(window_name.c_str(), {0.0f, 0.0f}, kCardFlags);
}

Card::~Card() {
    drawAccent();
    ImGui::EndChild();
}

void Card::drawAccent() const {
    if (!m_options.accent) return;

    // Drawn from inside the card: ImGui renders child windows on top of
    // their parent, so a strip drawn by the parent would be hidden.
    const ImVec2 min = ImGui::GetWindowPos();
    const ImVec2 max{min.x + to_pixels(kCardAccentWidth), min.y + ImGui::GetWindowSize().y};

    // Clipped to the strip and to the list the card is in: the card's own
    // clip rectangle excludes its padding, where the strip is, but a card
    // scrolled partly out of the list must not draw it over the header.
    ImVec2 clipMin = min;
    ImVec2 clipMax = max;
    if (const ImGuiWindow* parent_window = ImGui::GetCurrentWindow()->ParentWindow) {
        clipMin = ImMax(clipMin, parent_window->InnerClipRect.Min);
        clipMax = ImMin(clipMax, parent_window->InnerClipRect.Max);
    }
    if (clipMin.x >= clipMax.x || clipMin.y >= clipMax.y) return;  // scrolled out entirely

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->PushClipRect(clipMin, clipMax, false);
    drawList->AddRectFilled(min, max, toImU32(*m_options.accent, m_options.accentAlpha),
                            ImGui::GetStyle().ChildRounding, ImDrawFlags_RoundCornersLeft);
    drawList->PopClipRect();
}

// --- ScrollArea --------------------------------------------------------------

ScrollArea::ScrollArea(std::string_view id, ScrollState& state, float heightPixels) : m_state(state) {
    // The scrollbar is drawn inside BeginChild, in these colours: faded by
    // how visible it currently is.
    Style style;
    for (const ImGuiCol part : {ImGuiCol_ScrollbarGrab, ImGuiCol_ScrollbarGrabHovered,
                                ImGuiCol_ScrollbarGrabActive, ImGuiCol_ScrollbarBg}) {
        ImVec4 color = ImGui::GetStyle().Colors[part];
        color.w *= m_state.scrollbarAlpha;
        style.color(part, color);
    }

    // Reaches into the window's right padding and pads its own content by
    // the gap on both sides, starting that much further left, so the
    // content stays aligned with what is above it.
    const float gap = to_pixels(kScrollbarGap);
    // The content keeps the width of what is above it whether or not the
    // scrollbar shows (it lives in the outset): opening a section that makes
    // the list scroll, or a taller window that makes it stop, leaves every
    // field and button exactly as wide as before.
    const float contentWidth = ImGui::GetContentRegionAvail().x;
    ImGui::SetNextWindowContentSize({contentWidth, 0.0f});
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() - gap);
    style.style_variable(ImGuiStyleVar_WindowPadding, ImVec2{gap, 0.0f});
    const std::string window_name(id);
    ImGui::BeginChild(window_name.c_str(),
                      {contentWidth + 2.0f * gap + to_pixels(kScrollbarOutset), heightPixels},
                      ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse);
    style.restore();

    updateScrollbarVisibility();
    scrollSmoothly();
}

ScrollArea::~ScrollArea() { ImGui::EndChild(); }

void ScrollArea::updateScrollbarVisibility() {
    // Shown while the cursor is over the scrollbar's strip (a little wider
    // than the bar, so it is easy to reach) or while it is dragged.
    const ImGuiIO& io = ImGui::GetIO();
    const ImVec2 position = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    const float right = position.x + size.x;
    const float zoneLeft = right - ImGui::GetStyle().ScrollbarSize - to_pixels(kScrollbarReach);
    const bool is_mouse_near = ImGui::GetScrollMaxY() > 0.0f && io.MousePos.x >= zoneLeft &&
                               io.MousePos.x <= right + to_pixels(2.0f) &&
                               io.MousePos.y >= position.y && io.MousePos.y <= position.y + size.y;
    const bool is_dragging =
        ImGui::GetActiveID() != 0 &&
        ImGui::GetActiveID() == ImGui::GetWindowScrollbarID(ImGui::GetCurrentWindow(), ImGuiAxis_Y);

    const float fade_step = io.DeltaTime / kScrollbarFadeSeconds;
    m_state.scrollbarAlpha = std::clamp(
        m_state.scrollbarAlpha + ((is_mouse_near || is_dragging) ? fade_step : -fade_step), 0.0f,
        1.0f);
}

void ScrollArea::scrollSmoothly() {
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
        static_cast<float>(1.0 - std::exp(-static_cast<double>(io.DeltaTime) / kScrollSeconds));
    float next_scroll = current_scroll + (m_state.target_scroll - current_scroll) * scroll_fraction;
    if (std::abs(m_state.target_scroll - next_scroll) < 0.5f) next_scroll = m_state.target_scroll;
    if (next_scroll != current_scroll) ImGui::SetScrollY(next_scroll);
    m_state.last_applied_scroll = next_scroll;
}

}  // namespace gc::ui
