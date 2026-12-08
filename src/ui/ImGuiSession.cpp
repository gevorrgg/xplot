#include "ui/ImGuiSession.hpp"

#include "ui/Theme.hpp"

#include <imgui-SFML.h>
#include <imgui.h>

#include <stdexcept>

namespace gc::ui {

ImGuiSession::ImGuiSession(sf::RenderWindow& window, float pixelScale) {
    if (!ImGui::SFML::Init(window, /*loadDefaultFont=*/false)) {
        throw std::runtime_error("Cannot initialize ImGui-SFML");
    }
    ImGui::GetIO().IniFilename = nullptr;  // the layout is fixed, nothing to save
    applyTheme(pixelScale);
}

ImGuiSession::~ImGuiSession() { ImGui::SFML::Shutdown(); }

}  // namespace gc::ui
