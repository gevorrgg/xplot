#pragma once

/// @file FunctionList.hpp
/// @brief The sidebar's list of functions, one card per graph.

#include "plot/Scene.hpp"
#include "plot/graphs/GraphList.hpp"

#include <cstddef>
#include <optional>

namespace gc::ui {

/// The functions the user typed, each in a card: a color dot (click —
/// change color), the input field, an eye (show/hide), a delete button and
/// a typeset preview of the formula or the parse error. Enter in a field
/// adds an empty function below and moves the cursor there.
class FunctionList {
public:
    /// Draws the cards and the "Add function" button, and applies the edits.
    /// @p scene, if given, tells which implicit curves were not found in view.
    void draw(plot::GraphList& graphs, const plot::Scene* scene = nullptr);

private:
    /// Edits that change the list, applied after the loop over it.
    struct PendingEdits {
        std::optional<std::size_t> remove_index;
        bool should_add_graph = false;
    };

    void draw_card(plot::Graph& graph, std::size_t index, PendingEdits& pending_edits,
                   const plot::Scene* scene);

    /// The new function whose field gets the keyboard cursor next frame.
    std::optional<plot::GraphId> m_focus_request;
};

}  // namespace gc::ui
