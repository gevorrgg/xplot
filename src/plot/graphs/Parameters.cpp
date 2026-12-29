#include "plot/graphs/Parameters.hpp"

#include <algorithm>
#include <cmath>

namespace gc::plot {

double Parameter::snap_to_step(double v) const {
    v = std::clamp(v, min, max);
    if (!(step > 0.0)) return v;
    double snapped = min + std::round((v - min) / step) * step;
    if (snapped > max) snapped -= step;  // the last whole step inside the range
    return std::clamp(snapped, min, max);
}

Parameter* Parameters::find(std::string_view name) {
    const auto found = std::ranges::find(m_all, name, &Parameter::name);
    return found == m_all.end() ? nullptr : &*found;
}

void Parameters::sync_with_graphs(GraphList& graphs) {
    // The names in order of first appearance.
    std::vector<std::string> names;
    for (const Graph& graph : graphs) {
        for (const std::string& name : graph.parameters()) {
            if (std::ranges::find(names, name) == names.end()) names.push_back(name);
        }
    }

    // Used parameters first, in that order; a new name gets a new parameter.
    std::vector<Parameter> ordered;
    ordered.reserve(std::max(m_all.size(), names.size()));
    for (const std::string& name : names) {
        if (Parameter* existing = find(name)) {
            ordered.push_back(std::move(*existing));
            existing->name.clear();  // taken
        } else {
            ordered.push_back({.name = name});
        }
    }
    m_usedCount = ordered.size();
    for (Parameter& rest : m_all) {
        if (!rest.name.empty()) ordered.push_back(std::move(rest));
    }
    m_all = std::move(ordered);

    for (Graph& graph : graphs) {
        graph.setParameters([this](const std::string& name) {
            const Parameter* parameter = find(name);
            return parameter != nullptr ? parameter->value : 1.0;
        });
    }
}

void Parameters::animate(double elapsed_seconds) {
    for (Parameter& parameter : used()) {
        if (!parameter.is_playing) continue;
        const double span = parameter.max - parameter.min;
        if (!(span > 0.0)) continue;

        // The sweep runs smoothly underneath and the value follows it, step
        // by step. A value set by hand moves the sweep there.
        if (parameter.snap_to_step(parameter.playhead) != parameter.value)
            parameter.playhead = parameter.value;
        double value =
            parameter.playhead + parameter.direction * span * elapsed_seconds / kSweepSeconds;
        // Turn back at the ends (a long frame may overshoot by more than the range).
        for (int bounces = 0; bounces < 4 && (value > parameter.max || value < parameter.min); ++bounces) {
            if (value > parameter.max) {
                value = 2.0 * parameter.max - value;
                parameter.direction = -1;
            } else {
                value = 2.0 * parameter.min - value;
                parameter.direction = 1;
            }
        }
        parameter.playhead = std::clamp(value, parameter.min, parameter.max);
        parameter.value = parameter.snap_to_step(parameter.playhead);
    }
}

bool Parameters::isAnimating() const {
    return std::ranges::any_of(used(), &Parameter::is_playing);
}

}  // namespace gc::plot
