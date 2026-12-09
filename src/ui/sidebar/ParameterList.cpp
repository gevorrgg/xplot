#include "ui/sidebar/ParameterList.hpp"

#include "math/Formatter.hpp"
#include "ui/Theme.hpp"
#include "ui/widgets/Containers.hpp"
#include "ui/widgets/Context.hpp"
#include "ui/widgets/Widgets.hpp"

#include <imgui.h>

#include <algorithm>
#include <span>
#include <string>
#include <utility>

namespace gc::ui {
namespace {

/// Width of the fields for the slider's bounds, in logical points.
constexpr float kBoundWidth = 52.0f;

void drawParameter(plot::Parameter& parameter) {
    const IdScope id(parameter.name);
    const Card card("##parameter");
    const float spacing = ImGui::GetStyle().ItemSpacing.x;

    // Row: [▶] 𝑎 = [value]   step [ ]
    if (IconButton(parameter.playing ? Icon::Pause : Icon::Play, "play")
            .color(palette::kAccent)
            .tooltip(parameter.playing ? "Pause" : "Play: sweep between the bounds")) {
        parameter.playing = !parameter.playing;
    }
    ImGui::SameLine();
    Text(math::toPrettyMath(parameter.name) + " =").math().alignedToFrame();
    ImGui::SameLine();
    const float bound = px(kBoundWidth);
    const char* stepLabel = "step";
    const float stepLabelWidth = ImGui::CalcTextSize(stepLabel).x;
    const InputState value = NumberFields("value", std::span(&parameter.value, 1))
                                 .widthPixels(ImGui::GetContentRegionAvail().x - stepLabelWidth - bound -
                                              2.0f * spacing);
    if (value.changed) {
        // A value typed beyond the bounds moves them.
        parameter.min = std::min(parameter.min, parameter.value);
        parameter.max = std::max(parameter.max, parameter.value);
    }

    ImGui::SameLine();
    Text(stepLabel).muted().alignedToFrame();
    tooltip("The slider moves in steps of this size; 0 moves it freely.");
    ImGui::SameLine();
    const InputState step = NumberFields("step", std::span(&parameter.step, 1)).widthPixels(bound);
    if (step.changed) {
        parameter.step = std::max(0.0, parameter.step);
        parameter.value = parameter.snap(parameter.value);
    }

    // Row: [min] ────●──── [max]
    const InputState min = NumberFields("min", std::span(&parameter.min, 1)).widthPixels(bound);
    ImGui::SameLine();
    if (Slider("slider", parameter.value, parameter.min, parameter.max)
            .widthPixels(ImGui::GetContentRegionAvail().x - bound - spacing)) {
        parameter.value = parameter.snap(parameter.value);
        parameter.playing = false;  // the hand takes over
    }
    ImGui::SameLine();
    const InputState max = NumberFields("max", std::span(&parameter.max, 1)).widthPixels(bound);

    if (min.changed || max.changed) {
        if (parameter.min > parameter.max) std::swap(parameter.min, parameter.max);
        parameter.value = parameter.snap(parameter.value);
    }
}

}  // namespace

void drawParameterList(plot::Parameters& parameters) {
    if (parameters.used().empty()) return;

    Text("Parameters").bold();
    for (plot::Parameter& parameter : parameters.used()) drawParameter(parameter);
}

}  // namespace gc::ui
