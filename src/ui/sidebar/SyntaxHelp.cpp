#include "ui/sidebar/SyntaxHelp.hpp"

#include "ui/widgets/Widgets.hpp"

#include <imgui.h>

#include <array>
#include <string_view>

namespace gc::ui {
namespace {

struct SyntaxRow {
    std::string_view topic;
    std::string_view text;
};

constexpr std::array<SyntaxRow, 8> kSyntax{{
    {"Operators", "+   -   *   /   ^   ( )"},
    {"Functions",
     "sin cos tan cot sec csc, asin acos atan, sinh cosh tanh, exp ln log10 log2, "
     "sqrt cbrt abs sign, floor ceil round, min max"},
    {"Constants", "pi   e   tau"},
    {"Products", "2x = 2*x,  3(x+1),  (x-1)(x+1),  2pi,  ax = a*x"},
    {"Parameters", "any other letter, as in a x^2 + b, gets a slider; a_1 and k2 too"},
    {"Curves", "(cos(t), sin(t)) is a parametric curve; set the range of t below it"},
    {"Equations", "x^2 + y^2 = 1 draws every point where both sides are equal"},
    {"Notation", "you may write \"y = …\" or \"f(x) = …\""},
}};

}  // namespace

void drawSyntaxHelp() {
    if (!Section("Syntax reference")) return;

    // Two columns: the topic, and what may be written.
    if (!ImGui::BeginTable("##syntax", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_PadOuterX)) return;
    ImGui::TableSetupColumn("topic", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("text", ImGuiTableColumnFlags_WidthStretch);
    for (const SyntaxRow& row : kSyntax) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        Text(row.topic).muted();
        ImGui::TableNextColumn();
        Text(row.text).wrapped();
    }
    ImGui::EndTable();
}

}  // namespace gc::ui
