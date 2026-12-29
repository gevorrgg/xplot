#pragma once

/// @file Parameters.hpp
/// @brief The values of the parameters the formulas use (`a` in `a·sin(x)`).

#include "plot/graphs/GraphList.hpp"

#include <span>
#include <string>
#include <vector>

namespace gc::plot {

/// One parameter: its value and the range of its slider.
struct Parameter {
    std::string name;       ///< as written in the formulas
    double value = 1.0;     ///< the same in every graph that uses it
    double min = -10.0;     ///< left end of the slider
    double max = 10.0;      ///< right end of the slider
    double step = 0.0;      ///< the slider moves by this much: min, min + step, …; 0 — freely
    bool is_playing = false;  ///< the value sweeps between min and max by itself
    int direction = 1;      ///< which way it is sweeping: +1 up, −1 down
    double playhead = 1.0;  ///< where the sweep is, before snapping to the step

    /// @p unsnapped clamped to [min, max] and, with a step, moved to the nearest
    /// min + k·step inside the range.
    [[nodiscard]] double snap_to_step(double unsnapped) const;
};

/// Every parameter the graphs use, shared between them: `a` is the same
/// number in each formula that mentions it.
///
/// A parameter appears when a formula first uses it (with value 1) and is
/// hidden when none does any more — but kept, so that undoing an edit
/// brings it back with the value it had.
class Parameters {
public:
    /// Time a playing parameter takes to sweep from min to max, in seconds.
    static constexpr double sweep_seconds = 4.0;

    /// Brings the list up to date with the formulas in @p graphs and gives
    /// every graph the current values.
    void sync_with_graphs(GraphList& graphs);

    /// Advances the playing parameters by @p elapsed_seconds: each moves towards
    /// one end of its range and turns back there.
    void animate(double elapsed_seconds);

    /// The parameters some graph uses, in order of first appearance.
    [[nodiscard]] std::span<Parameter> used() {
        return std::span(m_parameters).first(m_used_count);
    }
    /// The same, read-only.
    [[nodiscard]] std::span<const Parameter> used() const {
        return std::span(m_parameters).first(m_used_count);
    }

    /// The parameter called @p name, or null if there is none.
    [[nodiscard]] Parameter* find(std::string_view name);

    /// True if a used parameter is playing.
    [[nodiscard]] bool is_animating() const;

private:
    std::vector<Parameter> m_parameters;  ///< the used ones first, then the forgotten ones
    std::size_t m_used_count = 0;
};

}  // namespace gc::plot
