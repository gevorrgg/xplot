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

constexpr std::string_view kMathY = "\U0001D466 = ";                      // "𝑦 = "
constexpr std::string_view kMathXY = "(\U0001D465, \U0001D466) = ";        // "(𝑥, 𝑦) = "
constexpr std::string_view kMathTIn = "\U0001D461 \u2208";                 // "𝑡 ∈"

/// The color dot. A click opens a popup with the palette and a color wheel;
/// hovering shows a soft halo.
void drawColorSwatch(plot::Graph& graph) {
    const float size = ImGui::GetFrameHeight();
    ImGui::InvisibleButton("##swatch", {size, size},
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left) || ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        ImGui::OpenPopup("##color");
    }

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const ImVec2 c{(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
    if (ImGui::IsItemHovered()) drawList->AddCircleFilled(c, size / 2.0f, toImU32(displayColor(graph.color()), 0.15f));
    if (graph.isVisible()) {
        drawList->AddCircleFilled(c, to_pixels(8.0f), toImU32(displayColor(graph.color())));
    } else {
        drawList->AddCircle(c, to_pixels(7.5f), toImU32(displayColor(graph.color())), 0,
                            to_pixels(2.0f));  // a ring: hidden
    }

    if (!ImGui::BeginPopup("##color")) return;
    Text("Graph color").muted();

    constexpr std::size_t kPerRow = 4;
    const float chip = to_pixels(32.0f);
    for (std::size_t i = 0; i < plot::kGraphColors.size(); ++i) {
        if (i % kPerRow != 0) ImGui::SameLine();
        const IdScope id(static_cast<int>(i));
        if (ImGui::ColorButton("##preset", toImVec4(plot::kGraphColors[i]), ImGuiColorEditFlags_NoTooltip,
                               {chip, chip})) {
            graph.setColor(plot::kGraphColors[i]);
        }
    }

    ImGui::Spacing();
    ImVec4 color = toImVec4(graph.color());
    ImGui::SetNextItemWidth(kPerRow * chip + (kPerRow - 1) * ImGui::GetStyle().ItemSpacing.x);
    if (ImGui::ColorPicker3("##picker", &color.x,
                            ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoInputs |
                                ImGuiColorEditFlags_PickerHueWheel)) {
        graph.setColor(toSfColor(color));
    }
    ImGui::EndPopup();
}

/// True if @p graph is an implicit curve that was traced and found nowhere
/// in view.
bool isImplicitCurveNotFound(const plot::Graph& graph, const plot::Scene* scene) {
    if (scene == nullptr || graph.kind() != plot::Graph::Kind::Implicit || !graph.isPlottable()) return false;
    const plot::SampledCurve* curve = scene->find_curve(graph.id());
    return curve != nullptr && curve->pieces.empty();
}

/// The formula typeset as math under the field, or why it cannot be read;
/// for a parametric curve also the range of t.
void drawFormulaPreview(plot::Graph& graph, const plot::Scene* scene) {
    if (graph.isBlank()) return;

    // Under the field, past the color dot.
    const Indented indent(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x);
    if (!graph.error().empty()) {
        Text(graph.error()).error().wrapped();
        return;
    }

    // An implicit curve is an equation already; the others get their left side.
    std::string_view lhs = kMathY;
    if (graph.isParametric()) lhs = kMathXY;
    if (graph.kind() == plot::Graph::Kind::Implicit) lhs = {};
    Text(std::string(lhs) + graph.prettyText())
        .math()
        .color(graph.isVisible() ? colors().text : colors().textMuted)
        .wrapped();
    if (!graph.notice().empty()) Text(graph.notice()).muted().wrapped();
    if (isImplicitCurveNotFound(graph, scene)) {
        Text("No curve found in view. A curve where both sides only touch, like x^2 + y^2 = 0, is not drawn.")
            .muted()
            .wrapped();
    }
    if (!graph.isParametric()) return;

    // Row: 𝑡 ∈ [from] [to]
    Text(kMathTIn).math().muted().alignedToFrame();
    ImGui::SameLine();
    std::array<double, 2> range{graph.range().min, graph.range().max};
    const InputState edit = NumberFields("t range", range).fillWidth();
    if (edit.was_changed) graph.setRange({range[0], range[1]});
}

}  // namespace

void FunctionList::draw(plot::GraphList& graphs, const plot::Scene* scene) {
    PendingEdits edits;
    for (std::size_t i = 0; i < graphs.size(); ++i) drawCard(graphs[i], i, edits, scene);

    if (Button("+   Add function").fullWidth().font(fonts().bold).textColor(colors().accent)) {
        edits.addEmpty = true;
    }

    if (edits.removeIndex) graphs.removeAt(*edits.removeIndex);
    if (edits.addEmpty) m_focusRequest = graphs.add().id();
}

void FunctionList::drawCard(plot::Graph& graph, std::size_t index, PendingEdits& edits, const plot::Scene* scene) {
    const IdScope id(static_cast<int>(graph.id()));
    const Card card("##card", {.accent = displayColor(graph.color()), .accentAlpha = graph.isVisible() ? 1.0f : 0.3f});

    // Row: [● color] [input field] [👁 show/hide] [× delete]
    drawColorSwatch(graph);
    ImGui::SameLine();

    const float buttonSize = ImGui::GetFrameHeight();
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const bool focus = m_focusRequest == graph.id();
    if (focus) m_focusRequest.reset();

    std::string text = graph.source();
    const InputState field = TextInput("source", text)
                                 .hint("e.g. sin(x) or 2x^2 - 1")
                                 .widthPixels(ImGui::GetContentRegionAvail().x - 2.0f * (buttonSize + spacing))
                                 .focus(focus);
    if (field.was_changed) graph.setSource(std::move(text));
    if (field.was_submitted) edits.addEmpty = true;

    ImGui::SameLine();
    const bool visible = graph.isVisible();
    if (IconButton(visible ? Icon::Eye : Icon::EyeClosed, "visibility")
            .color(visible ? colors().textMuted : colors().textFaint)) {
        graph.setVisible(!visible);
    }

    ImGui::SameLine();
    if (Button("×").id("delete").square().ghost().textColor(colors().textMuted)) {
        edits.removeIndex = index;
    }

    drawFormulaPreview(graph, scene);
}

}  // namespace gc::ui
