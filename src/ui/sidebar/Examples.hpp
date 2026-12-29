#pragma once

/// @file Examples.hpp
/// @brief The sidebar's example functions.

#include "plot/graphs/GraphList.hpp"

namespace gc::ui {

/// Example functions as typeset chips; a click adds one to @p graphs.
void draw_examples(plot::GraphList& graphs);

}  // namespace gc::ui
