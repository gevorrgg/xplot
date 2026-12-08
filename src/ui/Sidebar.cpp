#include "ui/Sidebar.hpp"

#include "math/Formatter.hpp"
#include "plot/Palette.hpp"
#include "plot/Zoom.hpp"
#include "ui/NumberFormat.hpp"
#include "ui/Theme.hpp"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <array>
#include <cfloat>
#include <string_view>

namespace gc::ui {
namespace {

constexpr ImGuiWindowFlags kPanelFlags =
    ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
    ImGuiWindowFlags_NoBringToFrontOnFocus;

constexpr ImGuiChildFlags kCardFlags =
    ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding;

/// Width of the colored strip on the left edge of a card.
constexpr float kCardAccentWidth = 4.0f;

constexpr std::string_view kMathY = "\U0001D466 = ";  // "𝑦 = "

constexpr std::array<std::string_view, 8> kExamples{
    "sin(x)",   "x^2 - 2", "1/x",      "sqrt(abs(x))",
    "e^(-x^2)", "tan(x)",  "x^3 - 3x", "floor(x)",
};

struct SyntaxRow {
    const char* topic;
    const char* text;
};

constexpr std::array<SyntaxRow, 5> kSyntax{{
    {"Operators", "+   -   *   /   ^   ( )"},
    {"Functions",
     "sin cos tan cot sec csc, asin acos atan, sinh cosh tanh, exp ln log10 log2, "
     "sqrt cbrt abs sign, floor ceil round, min max"},
    {"Constants", "pi   e   tau"},
    {"Products", "2x = 2*x,  3(x+1),  (x-1)(x+1),  2pi"},
    {"Notation", "you may write \"y = …\" or \"f(x) = …\""},
}};

/// Shows @p text in a tooltip using the regular UI font, whatever font is
/// active for the item itself.
void tooltip(const Fonts& fonts, const char* text) {
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) return;
    ImGui::BeginTooltip();
    ImGui::PushFont(fonts.body);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    ImGui::EndTooltip();
}

ImVec2 center(ImVec2 min, ImVec2 max) { return {(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f}; }

}  // namespace

void Sidebar::draw(plot::GraphList& graphs, plot::Viewport& viewport,
                   std::optional<plot::Vec2d> cursor) {
    const ImGuiViewport* screen = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(screen->Pos);
    ImGui::SetNextWindowSize({width(), screen->Size.y});
    ImGui::Begin("##sidebar", nullptr, kPanelFlags);

    drawHeader();

    // Scrollable middle part; the footer stays pinned to the bottom.
    const ImGuiStyle& style = ImGui::GetStyle();
    const float footerHeight = ImGui::GetFrameHeight() + 2.0f * style.ItemSpacing.y + 1.0f;
    ImGui::BeginChild("##scroll", {0.0f, -footerHeight}, ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoBackground);
    {
        PendingEdits edits;
        for (std::size_t i = 0; i < graphs.size(); ++i) {
            drawGraphCard(graphs[i], i, edits);
        }
        drawAddButton(edits);

        if (edits.removeIndex) graphs.removeAt(*edits.removeIndex);
        if (edits.addEmpty) m_focusRequest = graphs.add().id();

        ImGui::Dummy({0.0f, px(8.0f)});
        drawExamples(graphs);
        ImGui::Dummy({0.0f, px(4.0f)});
        drawSyntaxHelp();
    }
    ImGui::EndChild();

    drawFooter(viewport, cursor);

    // A hairline separating the panel from the plot.
    const float right = screen->Pos.x + width() - 0.5f;
    ImGui::GetWindowDrawList()->AddLine({right, screen->Pos.y}, {right, screen->Pos.y + screen->Size.y},
                                        ImGui::GetColorU32(ImGuiCol_Border));
    ImGui::End();
}

void Sidebar::drawHeader() const {
    ImGui::PushFont(m_fonts.title);
    ImGui::TextUnformatted("Function Plotter");
    ImGui::PopFont();

    ImGui::PushStyleColor(ImGuiCol_Text, palette::kTextMuted);
    ImGui::TextWrapped("Type a function of x and its graph appears instantly. "
                       "Scroll to zoom, drag to pan.");
    ImGui::PopStyleColor();
    ImGui::Dummy({0.0f, px(6.0f)});
}

void Sidebar::drawGraphCard(plot::Graph& graph, std::size_t index, PendingEdits& edits) {
    ImGui::PushID(static_cast<int>(graph.id()));

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {px(14.0f), px(12.0f)});
    ImGui::BeginChild("##card", {0.0f, 0.0f}, kCardFlags);
    ImGui::PopStyleVar();

    // Row: [● swatch] [input field] [× delete]
    drawVisibilitySwatch(graph);
    ImGui::SameLine();

    const float buttonSize = ImGui::GetFrameHeight();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - buttonSize -
                            ImGui::GetStyle().ItemSpacing.x);
    if (m_focusRequest == graph.id()) {
        ImGui::SetKeyboardFocusHere();
        m_focusRequest.reset();
    }

    std::string text = graph.source();
    if (ImGui::InputTextWithHint("##source", "e.g. sin(x) or 2x^2 - 1", &text)) {
        graph.setSource(std::move(text));
    }
    const bool enterPressed =
        ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
    if (ImGui::IsItemDeactivated() && enterPressed) edits.addEmpty = true;

    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, {0.0f, 0.0f, 0.0f, 0.0f});
    ImGui::PushStyleColor(ImGuiCol_Border, {0.0f, 0.0f, 0.0f, 0.0f});
    ImGui::PushStyleColor(ImGuiCol_Text, palette::kTextMuted);
    if (ImGui::Button("×##delete", {buttonSize, buttonSize})) edits.removeIndex = index;
    ImGui::PopStyleColor(3);
    tooltip(m_fonts, "Delete");

    drawFormulaPreview(graph);
    drawCardAccent(graph);

    ImGui::EndChild();
    ImGui::PopID();
}

void Sidebar::drawCardAccent(const plot::Graph& graph) const {
    // Drawn from inside the card: ImGui renders child windows on top of
    // their parent, so a strip drawn by the parent would be hidden.
    const ImVec2 min = ImGui::GetWindowPos();
    const ImVec2 max{min.x + px(kCardAccentWidth), min.y + ImGui::GetWindowSize().y};

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->PushClipRect(min, max, false);
    drawList->AddRectFilled(min, max, toImU32(graph.color(), graph.isVisible() ? 1.0f : 0.3f),
                            ImGui::GetStyle().ChildRounding, ImDrawFlags_RoundCornersLeft);
    drawList->PopClipRect();
}

void Sidebar::drawVisibilitySwatch(plot::Graph& graph) const {
    const float size = ImGui::GetFrameHeight();
    ImGui::InvisibleButton("##swatch", {size, size},
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);

    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) graph.setVisible(!graph.isVisible());
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) ImGui::OpenPopup("##color");

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImVec2 c = center(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    if (ImGui::IsItemHovered()) drawList->AddCircleFilled(c, size / 2.0f, toImU32(graph.color(), 0.15f));
    if (graph.isVisible()) {
        drawList->AddCircleFilled(c, px(8.0f), toImU32(graph.color()));
    } else {
        drawList->AddCircle(c, px(7.5f), toImU32(graph.color()), 0, px(2.0f));
    }

    tooltip(m_fonts, graph.isVisible() ? "Hide graph\nRight-click to change color"
                                       : "Show graph\nRight-click to change color");

    if (ImGui::BeginPopup("##color")) {
        ImGui::TextDisabled("Graph color");

        constexpr std::size_t kPerRow = 4;
        for (std::size_t i = 0; i < plot::kGraphColors.size(); ++i) {
            if (i % kPerRow != 0) ImGui::SameLine();
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::ColorButton("##preset", toImVec4(plot::kGraphColors[i]),
                                   ImGuiColorEditFlags_NoTooltip, {px(32.0f), px(32.0f)})) {
                graph.setColor(plot::kGraphColors[i]);
            }
            ImGui::PopID();
        }

        ImGui::Spacing();
        ImVec4 color = toImVec4(graph.color());
        ImGui::SetNextItemWidth(4.0f * px(32.0f) + 3.0f * ImGui::GetStyle().ItemSpacing.x);
        if (ImGui::ColorPicker3("##picker", &color.x,
                                ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoInputs |
                                    ImGuiColorEditFlags_PickerHueWheel)) {
            graph.setColor(toSfColor(color));
        }
        ImGui::EndPopup();
    }
}

void Sidebar::drawFormulaPreview(const plot::Graph& graph) const {
    if (graph.isBlank()) return;

    const float indent = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x;
    ImGui::Indent(indent);

    if (!graph.error().empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, palette::kError);
        ImGui::TextWrapped("%s", graph.error().c_str());
        ImGui::PopStyleColor();
    } else {
        const std::string formula = std::string(kMathY) + graph.prettyText();
        ImGui::PushFont(m_fonts.math);
        ImGui::PushStyleColor(ImGuiCol_Text, graph.isVisible() ? palette::kText : palette::kTextMuted);
        ImGui::TextWrapped("%s", formula.c_str());
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }

    ImGui::Unindent(indent);
}

void Sidebar::drawAddButton(PendingEdits& edits) const {
    ImGui::PushFont(m_fonts.bold);
    ImGui::PushStyleColor(ImGuiCol_Text, palette::kAccent);
    if (ImGui::Button("+   Add function", {-FLT_MIN, 0.0f})) edits.addEmpty = true;
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

void Sidebar::drawExamples(plot::GraphList& graphs) const {
    ImGui::PushFont(m_fonts.bold);
    ImGui::TextUnformatted("Examples");
    ImGui::PopFont();

    ImGui::PushFont(m_fonts.mathSmall);
    const ImGuiStyle& style = ImGui::GetStyle();
    const float available = ImGui::GetContentRegionAvail().x;
    float rowWidth = 0.0f;

    for (std::size_t i = 0; i < kExamples.size(); ++i) {
        const std::string label = math::toPrettyMath(kExamples[i]);
        const float width = ImGui::CalcTextSize(label.c_str()).x + 2.0f * style.FramePadding.x;

        // Flow layout: continue the row while the chip fits.
        if (i > 0 && rowWidth + style.ItemSpacing.x + width <= available) {
            ImGui::SameLine();
            rowWidth += style.ItemSpacing.x + width;
        } else {
            rowWidth = width;
        }

        ImGui::PushID(static_cast<int>(i));
        if (ImGui::Button(label.c_str())) graphs.add(std::string(kExamples[i]));
        ImGui::PopID();
        tooltip(m_fonts, kExamples[i].data());
    }
    ImGui::PopFont();
}

void Sidebar::drawSyntaxHelp() const {
    ImGui::PushFont(m_fonts.bold);
    const bool open = ImGui::CollapsingHeader("Syntax reference");
    ImGui::PopFont();
    if (!open) return;

    if (ImGui::BeginTable("##syntax", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_PadOuterX)) {
        ImGui::TableSetupColumn("topic", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("text", ImGuiTableColumnFlags_WidthStretch);
        for (const SyntaxRow& row : kSyntax) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", row.topic);
            ImGui::TableNextColumn();
            ImGui::TextWrapped("%s", row.text);
        }
        ImGui::EndTable();
    }
}

void Sidebar::drawFooter(plot::Viewport& viewport, std::optional<plot::Vec2d> cursor) const {
    ImGui::Separator();
    if (ImGui::Button("Reset view")) viewport.reset();
    tooltip(m_fonts, "Back to the origin (Home key)");

    // Zoom buttons: an alternative to the mouse wheel, zooming around the
    // centre of the plot.
    const float buttonSize = ImGui::GetFrameHeight();
    const sf::Vector2f plotCenter = viewport.canvasCenter();
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);  // keep zooming while held
    ImGui::SameLine();
    if (ImGui::Button("\u2212##zoomOut", {buttonSize, buttonSize})) {
        viewport.zoom(plotCenter, plot::zoom::factor(-plot::zoom::kPerStep));
    }
    tooltip(m_fonts, "Zoom out (\u2212 key)");
    ImGui::SameLine();
    if (ImGui::Button("+##zoomIn", {buttonSize, buttonSize})) {
        viewport.zoom(plotCenter, plot::zoom::factor(plot::zoom::kPerStep));
    }
    tooltip(m_fonts, "Zoom in (+ key)");
    ImGui::PopItemFlag();

    if (cursor) {
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("x = %s    y = %s", formatNumber(cursor->x).c_str(),
                            formatNumber(cursor->y).c_str());
    }
}

}  // namespace gc::ui
