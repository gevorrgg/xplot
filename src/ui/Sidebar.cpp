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
constexpr float island_rounding = 16.0f;

/// Corner radius of the small button that shows the hidden panel.
constexpr float show_button_rounding = 9.0f;

/// The strip that resizes the panel: how far it reaches into the panel (not
/// as far as the scrollbar) and out of it, in logical points.
constexpr float edge_inside = 2.0f;
constexpr float edge_outside = 6.0f;

/// The line that highlights the edge: its width in logical points, how long
/// the mouse must rest on the edge first, so that passing over it does not
/// flash, and the time to fade.
constexpr float edge_line_width = 1.5f;
constexpr double edge_hover_seconds = 0.3;
constexpr float edge_fade_seconds = 0.1f;

}  // namespace

float Sidebar::revealed_fraction() const {
    // Cubic ease-in-out: slow start, slow finish. The same curve both ways,
    // so a toggle mid-way turns the panel around where it is.
    const auto progress = static_cast<float>(std::clamp(m_reveal_progress, 0.0, 1.0));
    if (progress < 0.5f) return 4.0f * progress * progress * progress;
    const float remaining = 2.0f - 2.0f * progress;
    return 1.0f - remaining * remaining * remaining / 2.0f;
}

void Sidebar::advance_reveal(double elapsed_seconds) {
    const double step = std::clamp(elapsed_seconds, 0.0, 0.1) / reveal_seconds;
    m_reveal_progress = std::clamp(m_reveal_progress + (m_is_shown ? step : -step), 0.0, 1.0);
}

float Sidebar::width(float window_width) const {
    const float margins =
        m_placement == Placement::Floating ? to_pixels(2.0f * island_margin) : 0.0f;
    const float max_width =
        std::max(to_pixels(min_width), window_width - margins - to_pixels(min_plot_width));
    // Whole pixels, so the right edge stays sharp.
    return std::round(std::clamp(to_pixels(m_width), to_pixels(min_width), max_width));
}

float Sidebar::reserved_width(float window_width) const {
    const float margins =
        m_placement == Placement::Floating ? to_pixels(2.0f * island_margin) : 0.0f;
    return (width(window_width) + margins) * revealed_fraction();
}

sf::FloatRect Sidebar::bounds(sf::Vector2f window_size) const {
    const float panel_width = width(window_size.x);
    // Slides left by its own width (plus margin and shadow when floating).
    const float hidden_fraction = 1.0f - revealed_fraction();
    if (m_placement == Placement::Docked) {
        return {{-panel_width * hidden_fraction, 0.0f}, {panel_width, window_size.y}};
    }
    const float margin = to_pixels(island_margin);
    const float slide_distance = panel_width + to_pixels(2.0f * island_margin + 20.0f);
    return {{margin - slide_distance * hidden_fraction, margin},
            {panel_width, std::max(0.0f, window_size.y - 2.0f * margin)}};
}

sf::FloatRect Sidebar::show_button_bounds() const {
    const float margin = to_pixels(m_placement == Placement::Floating ? island_margin : 8.0f);
    const float size = to_pixels(32.0f);
    if (m_window_buttons && m_placement == Placement::Floating) {
        // In the window buttons' row, just right of them.
        const sf::FloatRect& buttons = *m_window_buttons;
        return {{buttons.position.x + buttons.size.x + to_pixels(14.0f),
                 buttons.getCenter().y - size / 2.0f},
                {size, size}};
    }
    return {{margin, margin}, {size, size}};
}

bool Sidebar::covers(sf::Vector2f point, sf::Vector2f window_size) const {
    if (m_edge_grab) return true;
    if (m_reveal_progress > 0.0 && bounds(window_size).contains(point)) return true;
    if (m_is_shown && edge_bounds(window_size).contains(point)) return true;
    return !m_is_shown && show_button_bounds().contains(point);
}

sf::FloatRect Sidebar::edge_bounds(sf::Vector2f window_size) const {
    // Between the rounded corners, where the edge is straight.
    const sf::FloatRect panel = bounds(window_size);
    const float corner_size =
        m_placement == Placement::Floating ? to_pixels(island_rounding) : 0.0f;
    return {
        {panel.position.x + panel.size.x - to_pixels(edge_inside), panel.position.y + corner_size},
        {to_pixels(edge_inside + edge_outside), std::max(1.0f, panel.size.y - 2.0f * corner_size)}};
}

void Sidebar::drag_edge(sf::Vector2f window_size) {
    // Only when the mouse moves: a mere click must not replace the chosen
    // width by what currently fits in the window.
    const ImGuiIO& io = ImGui::GetIO();
    if (!ImGui::IsMousePosValid() || io.MouseDelta.x == 0.0f) return;

    const float panel_left = m_placement == Placement::Floating ? to_pixels(island_margin) : 0.0f;
    const float new_width = io.MousePos.x - *m_edge_grab - panel_left;
    m_is_shown = new_width >= to_pixels(min_width) / 2.0f;
    m_width = new_width / to_pixels(1.0f);
    m_width = width(window_size.x) / to_pixels(1.0f);  // within the limits
}

void Sidebar::draw_edge(sf::Vector2f window_size) {
    if (m_edge_grab) drag_edge(window_size);
    if (!m_is_shown && !m_edge_grab) {
        m_edge_hover_seconds = 0.0;
        m_edge_glow = 0.0f;
        return;
    }

    // A window of its own, as it reaches out of the panel. It stays while
    // the edge is dragged, even with the panel hidden, to keep the mouse.
    sf::FloatRect edge = edge_bounds(window_size);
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
            m_width = default_width;
        } else {
            m_edge_grab = io.MousePos.x - (edge.position.x + to_pixels(edge_inside));
        }
    }
    if (!ImGui::IsItemActive()) m_edge_grab.reset();

    const bool is_hovered = ImGui::IsItemHovered();
    if (is_hovered || m_edge_grab) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);

    m_edge_hover_seconds = is_hovered ? m_edge_hover_seconds + io.DeltaTime : 0.0;
    const bool should_glow = m_edge_grab || m_edge_hover_seconds >= edge_hover_seconds;
    const float fade_step = io.DeltaTime / edge_fade_seconds;
    m_edge_glow = std::clamp(m_edge_glow + (should_glow ? fade_step : -fade_step), 0.0f, 1.0f);
    if (m_edge_glow > 0.0f) {
        ImVec4 color = ui::colors().text_faint;  // quiet: a hint, not an accent
        color.w *= m_edge_glow * revealed_fraction();
        const float line_x = origin.x + edge.position.x + to_pixels(edge_inside);
        const float half_width = to_pixels(edge_line_width) / 2.0f;
        const float top = origin.y + edge.position.y;
        ImGui::GetWindowDrawList()->AddRectFilled({line_x - half_width, top},
                                                  {line_x + half_width, top + edge.size.y},
                                                  ImGui::GetColorU32(color), half_width);
    }
    ImGui::End();
}

void Sidebar::draw(const Model& model) {
    advance_reveal(ImGui::GetIO().DeltaTime);
    const ImGuiViewport* screen = ImGui::GetMainViewport();
    // Before the panel: ImGui puts such fixed windows below those already
    // there, and the edge's highlight belongs on top.
    draw_edge({screen->Size.x, screen->Size.y});
    draw_show_button();
    if (m_reveal_progress <= 0.0) return;  // fully hidden

    const sf::FloatRect panel = bounds({screen->Size.x, screen->Size.y});
    const bool is_floating = m_placement == Placement::Floating;
    const Island island(
        "##sidebar",
        {
            .bounds = panel,
            .rounding = is_floating ? island_rounding : 0.0f,
            .translucent = is_floating,  // like a macOS sidebar: the plot shows through
            .shadow = is_floating,
            // Fades out gradually as it slides away: gone as it leaves the window.
            .alpha = revealed_fraction(),
            .lock_content_width = true,  // the scroll area reaches into the padding
        });

    draw_header();

    // The list scrolls; the footer below it stays pinned to the bottom.
    const float footer_height =
        ImGui::GetFrameHeight() + 2.0f * ImGui::GetStyle().ItemSpacing.y + 1.0f;
    {
        const ScrollArea list("##scroll", m_scroll, -footer_height);
        m_functions.draw(model.graphs, model.scene);
        ui::vertical_space(8.0f);
        if (!model.parameters.used().empty()) {
            ui::draw_parameter_list(model.parameters);
            ui::vertical_space(8.0f);
        }
        m_basis_editor.draw(model.basis, model.show_basis_vectors);
        ui::vertical_space(8.0f);
        ui::draw_examples(model.graphs);
        ui::vertical_space(4.0f);
        ui::draw_syntax_help();
    }
    ui::draw_footer(model.viewport, model.cursor);

    if (!is_floating) {
        // A hairline separating the docked panel from the plot.
        const float edge_x = screen->Pos.x + panel.size.x - 0.5f;
        ImGui::GetWindowDrawList()->AddLine({edge_x, screen->Pos.y},
                                            {edge_x, screen->Pos.y + screen->Size.y},
                                            ImGui::GetColorU32(ImGuiCol_Border));
    }
}

void Sidebar::draw_header() {
    const std::string hide_tooltip = "Hide sidebar (" + m_toggle_shortcut + ")";
    if (m_window_buttons && m_placement == Placement::Floating) {
        // The window buttons sit in the panel's top left corner. The hide
        // button ends their row, as far in from the right edge as they are
        // from the left; the title starts below them.
        const sf::FloatRect& buttons = *m_window_buttons;
        const ImVec2 window = ImGui::GetWindowPos();
        const float button_size = ImGui::GetFrameHeight();
        const float inset = buttons.position.x - window.x;
        const float icon_size = to_pixels(16.0f);  // the sidebar icon's width
        ImGui::SetCursorPos(
            {ImGui::GetWindowWidth() - inset - icon_size - (button_size - icon_size) / 2.0f,
             buttons.getCenter().y - window.y - button_size / 2.0f});
        if (IconButton(Icon::Sidebar, "hide").tooltip(hide_tooltip)) m_is_shown = false;
        ImGui::SetCursorPosY(buttons.position.y + buttons.size.y - window.y + to_pixels(14.0f));
        Text("XPlot").title();
    } else {
        Text("XPlot").title().aligned_to_frame();
        // Hide button, at the right end of the title row.
        ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::GetFrameHeight());
        if (IconButton(Icon::Sidebar, "hide").tooltip(hide_tooltip)) m_is_shown = false;
    }

    Text("Type a function of x and its graph appears instantly. Scroll to zoom, drag to pan.").muted().wrapped();
    ui::vertical_space(6.0f);
}

void Sidebar::draw_show_button() {
    // Fades in as the panel leaves, mostly near the end; a small island of
    // its own.
    const float hidden_fraction = 1.0f - revealed_fraction();
    const float alpha = hidden_fraction * hidden_fraction;
    if (alpha <= 0.0f) return;

    const sf::FloatRect button_bounds = show_button_bounds();
    const Island island("##showSidebar", {
                                             .bounds = button_bounds,
                                             .rounding = show_button_rounding,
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
    if (IconButton(Icon::Sidebar, "show").tooltip("Show sidebar (" + m_toggle_shortcut + ")"))
        m_is_shown = true;
}

}  // namespace gc::ui
