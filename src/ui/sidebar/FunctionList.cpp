#include "ui/sidebar/FunctionList.hpp"

#include "plot/Palette.hpp"
#include "ui/Theme.hpp"
#include "ui/widgets/Containers.hpp"
#include "ui/widgets/Context.hpp"
#include "ui/widgets/Widgets.hpp"

#include <imgui.h>

#include <array>
#include <string>
#include <string_view>
#include <utility>

namespace gc::ui {
namespace {

constexpr std::string_view y_equals = "\U0001D466 = ";                    // "𝑦 = "
constexpr std::string_view point_equals = "(\U0001D465, \U0001D466) = ";  // "(𝑥, 𝑦) = "
constexpr std::string_view t_belongs_to = "\U0001D461 \u2208";            // "𝑡 ∈"

void draw_color_swatch(plot::Graph& graph);
void draw_formula_preview(plot::Graph& graph, const plot::Scene* scene);
bool is_implicit_curve_not_found(const plot::Graph& graph, const plot::Scene* scene);

}  // namespace

void FunctionList::draw(plot::GraphList& graphs, const plot::Scene* scene) {
    PendingEdits pending_edits;
    for (std::size_t i = 0; i < graphs.size(); ++i) draw_card(graphs[i], i, pending_edits, scene);

    if (Button("+   Add function")
            .full_width()
            .font(ui::fonts().bold)
            .text_color(ui::colors().accent)) {
        pending_edits.should_add_graph = true;
    }

    if (pending_edits.remove_index) graphs.remove_at(*pending_edits.remove_index);
    if (pending_edits.should_add_graph) m_focus_request = graphs.add().id();
}

void FunctionList::draw_card(plot::Graph& graph, std::size_t index, PendingEdits& pending_edits,
                             const plot::Scene* scene) {
    const IdScope id(static_cast<int>(graph.id()));
    const Card card("##card", {.accent = ui::display_color(graph.color()),
                               .accent_alpha = graph.is_visible() ? 1.0f : 0.3f});

    // Row: [● color] [input field] [👁 show/hide] [× delete]
    draw_color_swatch(graph);
    ImGui::SameLine();

    const float button_size = ImGui::GetFrameHeight();
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const bool should_focus = m_focus_request == graph.id();
    if (should_focus) m_focus_request.reset();

    std::string text = graph.source();
    const InputState source_input =
        TextInput("source", text)
            .hint("e.g. sin(x) or 2x^2 - 1")
            .width_pixels(ImGui::GetContentRegionAvail().x - 2.0f * (button_size + spacing))
            .focus(should_focus);
    if (source_input.was_changed) graph.set_source(std::move(text));
    if (source_input.was_submitted) pending_edits.should_add_graph = true;

    ImGui::SameLine();
    const bool is_visible = graph.is_visible();
    if (IconButton(is_visible ? Icon::Eye : Icon::EyeClosed, "visibility")
            .color(is_visible ? ui::colors().text_muted : ui::colors().text_faint)) {
        graph.set_visible(!is_visible);
    }

    ImGui::SameLine();
    if (Button("×").id("delete").square().ghost().text_color(ui::colors().text_muted)) {
        pending_edits.remove_index = index;
    }

    draw_formula_preview(graph, scene);
}

namespace {

/// The color dot. A click opens a popup with the palette and a color wheel;
/// hovering shows a soft halo.
void draw_color_swatch(plot::Graph& graph) {
    const float swatch_size = ImGui::GetFrameHeight();
    ImGui::InvisibleButton("##swatch", {swatch_size, swatch_size},
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left) || ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        ImGui::OpenPopup("##color");
    }

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const ImVec2 center{(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
    if (ImGui::IsItemHovered())
        draw_list->AddCircleFilled(center, swatch_size / 2.0f,
                                   ui::to_im_u32(ui::display_color(graph.color()), 0.15f));
    if (graph.is_visible()) {
        draw_list->AddCircleFilled(center, to_pixels(8.0f),
                                   ui::to_im_u32(ui::display_color(graph.color())));
    } else {
        draw_list->AddCircle(center, to_pixels(7.5f),
                             ui::to_im_u32(ui::display_color(graph.color())), 0,
                             to_pixels(2.0f));  // a ring: hidden
    }

    if (!ImGui::BeginPopup("##color")) return;
    Text("Graph color").muted();

    constexpr std::size_t per_row = 4;
    const float chip_size = to_pixels(32.0f);
    for (std::size_t i = 0; i < plot::graph_colors.size(); ++i) {
        if (i % per_row != 0) ImGui::SameLine();
        const IdScope id(static_cast<int>(i));
        if (ImGui::ColorButton("##preset", ui::to_im_vec4(plot::graph_colors[i]),
                               ImGuiColorEditFlags_NoTooltip, {chip_size, chip_size})) {
            graph.set_color(plot::graph_colors[i]);
        }
    }

    ImGui::Spacing();
    ImVec4 color = ui::to_im_vec4(graph.color());
    ImGui::SetNextItemWidth(per_row * chip_size + (per_row - 1) * ImGui::GetStyle().ItemSpacing.x);
    if (ImGui::ColorPicker3("##picker", &color.x,
                            ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoInputs |
                                ImGuiColorEditFlags_PickerHueWheel)) {
        graph.set_color(ui::to_sf_color(color));
    }
    ImGui::EndPopup();
}

/// The formula typeset as math under the field, or why it cannot be read;
/// for a parametric curve also the range of t.
void draw_formula_preview(plot::Graph& graph, const plot::Scene* scene) {
    if (graph.is_blank()) return;

    // Under the field, past the color dot.
    const Indented indent(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x);
    if (!graph.error().empty()) {
        Text(graph.error()).error().wrapped();
        return;
    }

    // An implicit curve is an equation already; the others get their left side.
    std::string_view left_side = y_equals;
    if (graph.is_parametric()) left_side = point_equals;
    if (graph.kind() == plot::Graph::Kind::Implicit) left_side = {};
    Text(std::string(left_side) + graph.pretty_text())
        .math()
        .color(graph.is_visible() ? ui::colors().text : ui::colors().text_muted)
        .wrapped();
    if (!graph.notice().empty()) Text(graph.notice()).muted().wrapped();
    if (is_implicit_curve_not_found(graph, scene)) {
        Text("No curve found in view. A curve where both sides only touch, like x^2 + y^2 = 0, is not drawn.")
            .muted()
            .wrapped();
    }
    if (!graph.is_parametric()) return;

    // Row: 𝑡 ∈ [from] [to]
    Text(t_belongs_to).math().muted().aligned_to_frame();
    ImGui::SameLine();
    std::array<double, 2> range{graph.range().min, graph.range().max};
    const InputState range_input = NumberFields("t range", range).fill_width();
    if (range_input.was_changed) graph.set_range({range[0], range[1]});
}

/// True if @p graph is an implicit curve that was traced and found nowhere
/// in view.
bool is_implicit_curve_not_found(const plot::Graph& graph, const plot::Scene* scene) {
    if (scene == nullptr || graph.kind() != plot::Graph::Kind::Implicit || !graph.is_plottable())
        return false;
    const plot::SampledCurve* curve = scene->find_curve(graph.id());
    return curve != nullptr && curve->pieces.empty();
}

}  // namespace
}  // namespace gc::ui
