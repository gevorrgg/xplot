#include "ui/Cursor.hpp"

#include <imgui.h>
#include <imgui_internal.h>

namespace gc::ui {
namespace {

bool is_scrollbar_hovered();

}  // namespace

void use_pointer_over_clickable_items() {
    // Only items with an ID count as hovered — interactive ones; plain text
    // and images do not. Items that already chose a cursor (text fields:
    // the I-beam) keep it.
    if (!ImGui::IsAnyItemHovered()) return;
    if (ImGui::GetMouseCursor() != ImGuiMouseCursor_Arrow) return;
    if (is_scrollbar_hovered()) return;
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
}

namespace {

/// True if the item under the mouse is a scrollbar of the hovered window.
bool is_scrollbar_hovered() {
    const ImGuiContext& context = *ImGui::GetCurrentContext();
    ImGuiWindow* window = context.HoveredWindow;
    if (window == nullptr) return false;
    const ImGuiID hovered = ImGui::GetHoveredID();
    return hovered == ImGui::GetWindowScrollbarID(window, ImGuiAxis_Y) ||
           hovered == ImGui::GetWindowScrollbarID(window, ImGuiAxis_X);
}

}  // namespace
}  // namespace gc::ui
