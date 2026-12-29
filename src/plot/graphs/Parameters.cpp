#include "plot/graphs/Parameters.hpp"

#include <algorithm>
#include <cmath>

namespace gc::plot {

double Parameter::snap_to_step(double unsnapped) const {
    unsnapped = std::clamp(unsnapped, min, max);
    if (!(step > 0.0)) return unsnapped;
    double snapped = min + std::round((unsnapped - min) / step) * step;
    if (snapped > max) snapped -= step;  // the last whole step inside the range
    return std::clamp(snapped, min, max);
}

Parameter* Parameters::find(std::string_view name) {
    const auto parameter = std::ranges::find(m_parameters, name, &Parameter::name);
    return parameter == m_parameters.end() ? nullptr : &*parameter;
}

void Parameters::sync_with_graphs(GraphList& graphs) {
    // The names in order of first appearance.
    std::vector<std::string> used_names;
    for (const Graph& graph : graphs) {
        for (const std::string& name : graph.parameters()) {
            if (std::ranges::find(used_names, name) == used_names.end()) used_names.push_back(name);
        }
    }

    // Used parameters first, in that order; a new name gets a new parameter.
    std::vector<Parameter> used_first;
    used_first.reserve(std::max(m_parameters.size(), used_names.size()));
    for (const std::string& name : used_names) {
        if (Parameter* remembered = find(name)) {
            used_first.push_back(std::move(*remembered));
            remembered->name.clear();  // taken
        } else {
            used_first.push_back({.name = name});
        }
    }
    m_used_count = used_first.size();
    for (Parameter& unused : m_parameters) {
        if (!unused.name.empty()) used_first.push_back(std::move(unused));
    }
    m_parameters = std::move(used_first);

    for (Graph& graph : graphs) {
        graph.set_parameters([this](const std::string& name) {
            const Parameter* parameter = find(name);
            return parameter != nullptr ? parameter->value : 1.0;
        });
    }
}

void Parameters::animate(double elapsed_seconds) {
    for (Parameter& parameter : used()) {
        if (!parameter.is_playing) continue;
        const double range_width = parameter.max - parameter.min;
        if (!(range_width > 0.0)) continue;

        // The sweep runs smoothly underneath and the value follows it, step
        // by step. A value set by hand moves the sweep there.
        if (parameter.snap_to_step(parameter.playhead) != parameter.value)
            parameter.playhead = parameter.value;
        double new_playhead = parameter.playhead +
                              parameter.direction * range_width * elapsed_seconds / sweep_seconds;
        // Turn back at the ends (a long frame may overshoot by more than the range).
        for (int bounces = 0;
             bounces < 4 && (new_playhead > parameter.max || new_playhead < parameter.min);
             ++bounces) {
            if (new_playhead > parameter.max) {
                new_playhead = 2.0 * parameter.max - new_playhead;
                parameter.direction = -1;
            } else {
                new_playhead = 2.0 * parameter.min - new_playhead;
                parameter.direction = 1;
            }
        }
        parameter.playhead = std::clamp(new_playhead, parameter.min, parameter.max);
        parameter.value = parameter.snap_to_step(parameter.playhead);
    }
}

bool Parameters::is_animating() const {
    return std::ranges::any_of(used(), &Parameter::is_playing);
}

}  // namespace gc::plot
