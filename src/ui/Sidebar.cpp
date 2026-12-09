#include "ui/Sidebar.hpp"

#include "ui/sidebar/Examples.hpp"
#include "ui/sidebar/Footer.hpp"
#include "ui/sidebar/ParameterList.hpp"
#include "ui/sidebar/SyntaxHelp.hpp"
#include "ui/widgets/Widgets.hpp"

#include <imgui.h>

#include <algorithm>

namespace gc::ui {
namespace {

/// Corner radius of the floating panel, in logical points (macOS windows
/// and sidebars use about this).
constexpr float kIslandRounding = 16.0f;

/// Corner radius of the small button that shows the hidden panel.
constexpr float kShowButtonRounding = 9.0f;

}  // namespace

float Sidebar::revealed() const {
    // Cubic ease-in-out: slow start, slow finish. The same curve both ways,
    // so a toggle mid-way turns the panel around where it is.
    const auto t = static_cast<float>(std::clamp(m_reveal, 0.0, 1.0));
    if (t < 0.5f) return 4.0f * t * t * t;
    const float u = 2.0f - 2.0f * t;
    return 1.0f - u * u * u / 2.0f;
}

void Sidebar::advanceReveal(double dtSeconds) {
    const double step = std::clamp(dtSeconds, 0.0, 0.1) / kRevealSeconds;
    m_reveal = std::clamp(m_reveal + (m_shown ? step : -step), 0.0, 1.0);
}

sf::FloatRect Sidebar::bounds(sf::Vector2f windowSize) const {
    // Slides left by its own width (plus margin and shadow when floating).
    const float hidden = 1.0f - revealed();
    if (m_placement == Placement::Docked) {
        return {{-px(kWidth) * hidden, 0.0f}, {px(kWidth), windowSize.y}};
    }
    const float margin = px(kIslandMargin);
    const float travel = px(kWidth + 2.0f * kIslandMargin + 20.0f);
    return {{margin - travel * hidden, margin}, {px(kWidth), std::max(0.0f, windowSize.y - 2.0f * margin)}};
}

sf::FloatRect Sidebar::showButtonBounds() const {
    const float margin = px(m_placement == Placement::Floating ? kIslandMargin : 8.0f);
    const float size = px(32.0f);
    if (m_windowButtons && m_placement == Placement::Floating) {
        // In the window buttons' row, just right of them.
        const sf::FloatRect& buttons = *m_windowButtons;
        return {{buttons.position.x + buttons.size.x + px(14.0f), buttons.getCenter().y - size / 2.0f}, {size, size}};
    }
    return {{margin, margin}, {size, size}};
}

bool Sidebar::covers(sf::Vector2f point, sf::Vector2f windowSize) const {
    if (m_reveal > 0.0 && bounds(windowSize).contains(point)) return true;
    return !m_shown && showButtonBounds().contains(point);
}

void Sidebar::draw(plot::GraphList& graphs, plot::Parameters& parameters, plot::Viewport& viewport,
                   plot::AnimatedBasis& basis, bool& showBasisVectors, std::optional<plot::Vec2d> cursor) {
    advanceReveal(ImGui::GetIO().DeltaTime);
    drawShowButton();
    if (m_reveal <= 0.0) return;  // fully hidden

    const ImGuiViewport* screen = ImGui::GetMainViewport();
    const sf::FloatRect panel = bounds({screen->Size.x, screen->Size.y});
    const bool floating = m_placement == Placement::Floating;
    const Island island("##sidebar", {
        .bounds = panel,
        .rounding = floating ? kIslandRounding : 0.0f,
        .translucent = floating,  // like a macOS sidebar: the plot shows through
        .shadow = floating,
        // Fades out gradually as it slides away: gone as it leaves the window.
        .alpha = revealed(),
        .lockContentWidth = true,             // the scroll area reaches into the padding
    });

    drawHeader();

    // The list scrolls; the footer below it stays pinned to the bottom.
    const float footerHeight = ImGui::GetFrameHeight() + 2.0f * ImGui::GetStyle().ItemSpacing.y + 1.0f;
    {
        const ScrollArea list("##scroll", m_scroll, -footerHeight);
        m_functions.draw(graphs);
        verticalSpace(8.0f);
        if (!parameters.used().empty()) {
            drawParameterList(parameters);
            verticalSpace(8.0f);
        }
        m_basisEditor.draw(basis, showBasisVectors);
        verticalSpace(8.0f);
        drawExamples(graphs);
        verticalSpace(4.0f);
        drawSyntaxHelp();
    }
    drawFooter(viewport, cursor);

    if (!floating) {
        // A hairline separating the docked panel from the plot.
        const float right = screen->Pos.x + panel.size.x - 0.5f;
        ImGui::GetWindowDrawList()->AddLine({right, screen->Pos.y}, {right, screen->Pos.y + screen->Size.y},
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
        const float frame = ImGui::GetFrameHeight();
        const float inset = buttons.position.x - window.x;
        const float glyph = px(16.0f);  // the sidebar icon's width
        ImGui::SetCursorPos({ImGui::GetWindowWidth() - inset - glyph - (frame - glyph) / 2.0f,
                             buttons.getCenter().y - window.y - frame / 2.0f});
        if (IconButton(Icon::Sidebar, "hide").tooltip(hideTooltip)) m_shown = false;
        ImGui::SetCursorPosY(buttons.position.y + buttons.size.y - window.y + px(14.0f));
        Text("XPlot").title();
    } else {
        Text("XPlot").title().alignedToFrame();
        // Hide button, at the right end of the title row.
        ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::GetFrameHeight());
        if (IconButton(Icon::Sidebar, "hide").tooltip(hideTooltip)) m_shown = false;
    }

    Text("Type a function of x and its graph appears instantly. Scroll to zoom, drag to pan.").muted().wrapped();
    verticalSpace(6.0f);
}

void Sidebar::drawShowButton() {
    // Fades in as the panel leaves, mostly near the end; a small island of
    // its own.
    const float hidden = 1.0f - revealed();
    const float alpha = hidden * hidden;
    if (alpha <= 0.0f) return;

    const sf::FloatRect box = showButtonBounds();
    const Island island("##showSidebar", {
        .bounds = box,
        .rounding = kShowButtonRounding,
        .translucent = true,
        .shadow = m_placement == Placement::Floating,
        .alpha = alpha,
        .padding = ImVec2{0.0f, 0.0f},
        .scrollbar = false,
    });

    // The icon in the middle of the island.
    const float icon = ImGui::GetFrameHeight();
    ImGui::SetCursorPos({(box.size.x - icon) / 2.0f, (box.size.y - icon) / 2.0f});
    if (IconButton(Icon::Sidebar, "show").tooltip("Show sidebar (" + m_toggleShortcut + ")")) m_shown = true;
}

}  // namespace gc::ui
