#pragma once

/// @file ParameterList.hpp
/// @brief The sidebar's sliders for the parameters the formulas use.

#include "plot/graphs/Parameters.hpp"

namespace gc::ui {

/// A card per parameter: play/pause, its name and value, the slider's step,
/// and a slider between two editable bounds. Draws nothing when no formula uses a
/// parameter.
void draw_parameter_list(plot::Parameters& parameters);

}  // namespace gc::ui
