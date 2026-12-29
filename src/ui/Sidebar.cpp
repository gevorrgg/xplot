#include "ui/Sidebar.hpp"

#include "ui/Theme.hpp"
#include "ui/sidebar/Examples.hpp"
#include "ui/sidebar/Footer.hpp"
#include "ui/sidebar/ParameterList.hpp"
#include "ui/sidebar/SyntaxHelp.hpp"
#include "ui/widgets/Widgets.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace gc::ui {
namespace {

/// Corner radius of the floating panel, in logical points (macOS windows
/// and sidebars use about this).
constexpr float kIslandRounding = 16.0f;

/// Corner radius of the small button that shows the hidden panel.
constexpr float kShowButtonRounding = 9.0f;

/// The strip that resizes the panel: how far it reaches into the panel (not
/// as far as the scrollbar) and out of it, in logical points.
constexpr float kEdgeInside = 2.0f;
constexpr float kEdgeOutside = 6.0f;

/// The line that highlights the edge: its width in logical points, how long
/// the mouse must rest on the edge first, so that passing over it does not
/// flash, and the time to fade.
constexpr float kEdgeLineWidth = 1.5f;
constexpr double kEdgeHoverSeconds = 0.3;
constexpr float kEdgeFadeSeconds = 0.1f;

}  // namespace

float Sidebar::revealed_fraction() const {
    // Cubic ease-in-out: slow start, slow finish. The same curve both ways,
    // so a toggle mid-way turns the panel around where it is.
    const auto progress = static_cast<float>(std::clamp(m_reveal_progress, 0.0, 1.0));
    if (progress < 0.5f) return 4.0f * progress * progress * progress;
    const float remaining = 2.0f - 2.0f * progress;
    return 1.0f - remaining * remaining * remaining / 2.0f;
}

void Sidebar::advanceReveal(double elapsed_seconds) {
    const double step = std::clamp(elapsed_seconds, 0.0, 0.1) / kRevealSeconds;
    m_reveal_progress = std::clamp(m_reveal_progress + (m_is_shown ? step : -step), 0.0, 1.0);
}

float Sidebar::width(float windowWidth) const {
    const float margins =
        m_placement == Placement::Floating ? to_pixels(2.0f * kIslandMargin) : 0.0f;
    const float max_width =
        std::max(to_pixels(kMinWidth), windowWidth - margins - to_pixels(kMinPlotWidth));
    // Whole pixels, so the right edge stays sharp.
    return std::round(std::clamp(to_pixels(m_width), to_pixels(kMinWidth), max_width));
}

float Sidebar::reservedWidth(float windowWidth) const {
    const float margins =
        m_placement == Placement::Floating ? to_pixels(2.0f * kIslandMargin) : 0.0f;
    return (width(windowWidth) + margins) * revealed_fraction();
}

sf::FloatRect Sidebar::bounds(sf::Vector2f windowSize) const {
    const float panelWidth = width(windowSize.x);
    // Slides left by its own width (plus margin and shadow when floating).
    const float hidden_fraction = 1.0f - revealed_fraction();
    if (m_placement == Placement::Docked) {
        return {{-panelWidth * hidden_fraction, 0.0f}, {panelWidth, windowSize.y}};
    }
    const float margin = to_pixels(kIslandMargin);
    const float slide_distance = panelWidth + to_pixels(2.0f * kIslandMargin + 20.0f);
    return {{margin - slide_distance * hidden_fraction, margin},
            {panelWidth, std::max(0.0f, windowSize.y - 2.0f * margin)}};
}

sf::FloatRect Sidebar::showButtonBounds() const {
    const float margin = to_pixels(m_placement == Placement::Floating ? kIslandMargin : 8.0f);
    const float size = to_pixels(32.0f);
    if (m_windowButtons && m_placement == Placement::Floating) {
        // In the window buttons' row, just right of them.
        const sf::FloatRect& buttons = *m_windowButtons;
        return {{buttons.position.x + buttons.size.x + to_pixels(14.0f),
                 buttons.getCenter().y - size / 2.0f},
                {size, size}};
    }
    return {{margin, margin}, {size, size}};
}

bool Sidebar::covers(sf::Vector2f point, sf::Vector2f windowSize) const {
    if (m_edgeGrab) return true;
    if (m_reveal_progress > 0.0 && bounds(windowSize).contains(point)) return true;
    if (m_is_shown && edgeBounds(windowSize).contains(point)) return true;
    return !m_is_shown && showButtonBounds().contains(point);
}

sf::FloatRect Sidebar::edgeBounds(sf::Vector2f windowSize) const {
    // Between the rounded corners, where the edge is straight.
    const sf::FloatRect panel = bounds(windowSize);
    const float corner_size =
        m_placement == Placement::Floating ? to_pixels(kIslandRounding) : 0.0f;
    return {
        {panel.position.x + panel.size.x - to_pixels(kEdgeInside), panel.position.y + corner_size},
        {to_pixels(kEdgeInside + kEdgeOutside), std::max(1.0f, panel.size.y - 2.0f * corner_size)}};
}

void Sidebar::dragEdge(sf::Vector2f windowSize) {
    // Only when the mouse moves: a mere click must not replace the chosen
    // width by what currently fits in the window.
    const ImGuiIO& io = ImGui::GetIO();
    if (!ImGui::IsMousePosValid() || io.MouseDelta.x == 0.0f) return;

    const float panel_left = m_placement == Placement::Floating ? to_pixels(kIslandMargin) : 0.0f;
    const float new_width = io.MousePos.x - *m_edgeGrab - panel_left;
    m_is_shown = new_width >= to_pixels(kMinWidth) / 2.0f;
    m_width = new_width / to_pixels(1.0f);
    m_width = width(windowSize.x) / to_pixels(1.0f);  // within the limits
}

void Sidebar::drawEdge(sf::Vector2f windowSize) {
    if (m_edgeGrab) dragEdge(windowSize);
    if (!m_is_shown && !m_edgeGrab) {
        m_edge_hover_seconds = 0.0;
        m_edgeGlow = 0.0f;
        return;
    }

    // A window of its own, as it reaches out of the panel. It stays while
    // the edge is dragged, even with the panel hidden, to keep the mouse.
    sf::FloatRect edge = edgeBounds(windowSize);
    edge.position.x = std::max(edge.position.x, 0.0f);  // ImGui skips windows off the screen
    const ImVec2 origin = ImGui::GetMainViewport()->Pos;
    ImGui::SetNextWindowPos({origin.x + edge.position.x, origin.y + edge.position.y});
    ImGui::SetNextWindowSize({edge.size.x, edge.size.y});
    Style window;
    window.padding(0.0f, 0.0f).style_variable(ImGuiStyleVar_WindowMinSize, ImVec2{1.0f, 1.0f});
    ImGui::Begin("##sidebarEdge", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
                     ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav);
    window.restore();

    ImGui::InvisibleButton("edge", {edge.size.x, edge.size.y});
    const ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsItemActivated()) {
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            m_width = kDefaultWidth;
        } else {
            m_edgeGrab = io.MousePos.x - (edge.position.x + to_pixels(kEdgeInside));
        }
    }
    if (!ImGui::IsItemActive()) m_edgeGrab.reset();

    const bool is_hovered = ImGui::IsItemHovered();
    if (is_hovered || m_edgeGrab) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);

    m_edge_hover_seconds = is_hovered ? m_edge_hover_seconds + io.DeltaTime : 0.0;
    const bool should_glow = m_edgeGrab || m_edge_hover_seconds >= kEdgeHoverSeconds;
    const float fade_step = io.DeltaTime / kEdgeFadeSeconds;
    m_edgeGlow = std::clamp(m_edgeGlow + (should_glow ? fade_step : -fade_step), 0.0f, 1.0f);
    if (m_edgeGlow > 0.0f) {
        ImVec4 color = colors().textFaint;  // quiet: a hint, not an accent
        color.w *= m_edgeGlow * revealed_fraction();
        const float line_x = origin.x + edge.position.x + to_pixels(kEdgeInside);
        const float half_width = to_pixels(kEdgeLineWidth) / 2.0f;
        const float top = origin.y + edge.position.y;
        ImGui::GetWindowDrawList()->AddRectFilled({line_x - half_width, top},
                                                  {line_x + half_width, top + edge.size.y},
                                                  ImGui::GetColorU32(color), half_width);
    }
    ImGui::End();
}

void Sidebar::draw(const Model& model) {
    advanceReveal(ImGui::GetIO().DeltaTime);
    const ImGuiViewport* screen = ImGui::GetMainViewport();
    // Before the panel: ImGui puts such fixed windows below those already
    // there, and the edge's highlight belongs on top.
    drawEdge({screen->Size.x, screen->Size.y});
    drawShowButton();
    if (m_reveal_progress <= 0.0) return;  // fully hidden

    const sf::FloatRect panel = bounds({screen->Size.x, screen->Size.y});
    const bool is_floating = m_placement == Placement::Floating;
    const Island island(
        "##sidebar",
        {
            .bounds = panel,
            .rounding = is_floating ? kIslandRounding : 0.0f,
            .translucent = is_floating,  // like a macOS sidebar: the plot shows through
            .shadow = is_floating,
            // Fades out gradually as it slides away: gone as it leaves the window.
            .alpha = revealed_fraction(),
            .lockContentWidth = true,  // the scroll area reaches into the padding
        });

    drawHeader();

    // The list scrolls; the footer below it stays pinned to the bottom.
    const float footerHeight = ImGui::GetFrameHeight() + 2.0f * ImGui::GetStyle().ItemSpacing.y + 1.0f;
    {
        const ScrollArea list("##scroll", m_scroll, -footerHeight);
        m_functions.draw(model.graphs, model.scene);
        verticalSpace(8.0f);
        if (!model.parameters.used().empty()) {
            drawParameterList(model.parameters);
            verticalSpace(8.0f);
        }
        m_basisEditor.draw(model.basis, model.showBasisVectors);
        verticalSpace(8.0f);
        drawExamples(model.graphs);
        verticalSpace(4.0f);
        drawSyntaxHelp();
    }
    drawFooter(model.viewport, model.cursor);

    if (!is_floating) {
        // A hairline separating the docked panel from the plot.
        const float edge_x = screen->Pos.x + panel.size.x - 0.5f;
        ImGui::GetWindowDrawList()->AddLine({edge_x, screen->Pos.y},
                                            {edge_x, screen->Pos.y + screen->Size.y},
                                            ImGui::GetColorU32(ImGuiCol_Border));
    }
}

void Sidebar::drawHeader() {
    const std::string hideTooltip = "Hide sidebar (" + m_toggleShortcut + ")";
    if (m_windowButtons && m_placement == Placement::Floating) {
        // The window buttons sit in the panel's top left corner. The hide
        // button ends their row, as far in from the right edge as they are
        // from the left; the title starts below them.
        const sf::FloatRect& buttons = *m_windowButtons;
        const ImVec2 window = ImGui::GetWindowPos();
        const float button_size = ImGui::GetFrameHeight();
        const float inset = buttons.position.x - window.x;
        const float icon_size = to_pixels(16.0f);  // the sidebar icon's width
        ImGui::SetCursorPos(
            {ImGui::GetWindowWidth() - inset - icon_size - (button_size - icon_size) / 2.0f,
             buttons.getCenter().y - window.y - button_size / 2.0f});
        if (IconButton(Icon::Sidebar, "hide").tooltip(hideTooltip)) m_is_shown = false;
        ImGui::SetCursorPosY(buttons.position.y + buttons.size.y - window.y + to_pixels(14.0f));
        Text("XPlot").title();
    } else {
        Text("XPlot").title().alignedToFrame();
        // Hide button, at the right end of the title row.
        ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::GetFrameHeight());
        if (IconButton(Icon::Sidebar, "hide").tooltip(hideTooltip)) m_is_shown = false;
    }

    Text("Type a function of x and its graph appears instantly. Scroll to zoom, drag to pan.").muted().wrapped();
    verticalSpace(6.0f);
}

void Sidebar::drawShowButton() {
    // Fades in as the panel leaves, mostly near the end; a small island of
    // its own.
    const float hidden_fraction = 1.0f - revealed_fraction();
    const float alpha = hidden_fraction * hidden_fraction;
    if (alpha <= 0.0f) return;

    const sf::FloatRect button_bounds = showButtonBounds();
    const Island island("##showSidebar", {
                                             .bounds = button_bounds,
                                             .rounding = kShowButtonRounding,
                                             .translucent = true,
                                             .shadow = m_placement == Placement::Floating,
                                             .alpha = alpha,
                                             .padding = ImVec2{0.0f, 0.0f},
                                             .scrollbar = false,
                                         });

    // The icon in the middle of the island.
    const float icon_size = ImGui::GetFrameHeight();
    ImGui::SetCursorPos(
        {(button_bounds.size.x - icon_size) / 2.0f, (button_bounds.size.y - icon_size) / 2.0f});
    if (IconButton(Icon::Sidebar, "show").tooltip("Show sidebar (" + m_toggleShortcut + ")"))
        m_is_shown = true;
}

}  // namespace gc::ui
