#include "ui/sidebar/ParameterList.hpp"

#include "math/Formatter.hpp"
#include "ui/Theme.hpp"
#include "ui/widgets/Containers.hpp"
#include "ui/widgets/Context.hpp"
#include "ui/widgets/Widgets.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace gc::ui {
namespace {

/// Width of the fields for the slider's bounds, in logical points.
constexpr float bound_width = 52.0f;

/// Largest magnitude a field accepts. A typed `1e999` is infinite, which a
/// slider cannot span (ImGui asserts its bounds are within ±DBL_MAX/2) and
/// which would turn every value into NaN.
constexpr double largest_value = 1e15;

void draw_parameter(plot::Parameter& parameter);
double clamp_to_finite(double number);

}  // namespace

void draw_parameter_list(plot::Parameters& parameters) {
    if (parameters.used().empty()) return;

    Text("Parameters").bold();
    for (plot::Parameter& parameter : parameters.used()) draw_parameter(parameter);
}

namespace {

void draw_parameter(plot::Parameter& parameter) {
    const IdScope id(parameter.name);
    const Card card("##parameter");
    const float spacing = ImGui::GetStyle().ItemSpacing.x;

    // Row: [▶] 𝑎 = [value]   step [ ]
    if (IconButton(parameter.is_playing ? Icon::Pause : Icon::Play, "play")
            .color(ui::colors().accent)
            .tooltip(parameter.is_playing ? "Pause" : "Play: sweep between the bounds")) {
        parameter.is_playing = !parameter.is_playing;
    }
    ImGui::SameLine();
    Text(math::to_pretty_math(parameter.name) + " =").math().aligned_to_frame();
    ImGui::SameLine();
    const float field_width = to_pixels(bound_width);
    const char* step_label = "step";
    const float step_label_width = ImGui::CalcTextSize(step_label).x;
    const InputState value_input =
        NumberFields("value", parameter.value)
            .width_pixels(ImGui::GetContentRegionAvail().x - step_label_width - field_width -
                          2.0f * spacing);
    if (value_input.was_changed) {
        parameter.value = clamp_to_finite(parameter.value);
        // A value typed beyond the bounds moves them.
        parameter.min = std::min(parameter.min, parameter.value);
        parameter.max = std::max(parameter.max, parameter.value);
    }

    ImGui::SameLine();
    Text(step_label).muted().aligned_to_frame();
    ui::tooltip("The slider moves in steps of this size; 0 moves it freely.");
    ImGui::SameLine();
    const InputState step_input = NumberFields("step", parameter.step).width_pixels(field_width);
    if (step_input.was_changed) {
        parameter.step = std::max(0.0, clamp_to_finite(parameter.step));
        parameter.value = parameter.snap_to_step(parameter.value);
    }

    // Row: [min] ────●──── [max]
    const InputState min_input = NumberFields("min", parameter.min).width_pixels(field_width);
    ImGui::SameLine();
    if (Slider("slider", parameter.value, parameter.min, parameter.max)
            .width_pixels(ImGui::GetContentRegionAvail().x - field_width - spacing)) {
        parameter.value = parameter.snap_to_step(parameter.value);
        parameter.is_playing = false;  // the hand takes over
    }
    ImGui::SameLine();
    const InputState max_input = NumberFields("max", parameter.max).width_pixels(field_width);

    if (min_input.was_changed || max_input.was_changed) {
        parameter.min = clamp_to_finite(parameter.min);
        parameter.max = clamp_to_finite(parameter.max);
        if (parameter.min > parameter.max) std::swap(parameter.min, parameter.max);
        parameter.value = parameter.snap_to_step(parameter.value);
    }
}

/// @p number as a number the slider can work with: finite and not huge.
double clamp_to_finite(double number) {
    return std::isfinite(number) ? std::clamp(number, -largest_value, largest_value) : 0.0;
}

}  // namespace
}  // namespace gc::ui
