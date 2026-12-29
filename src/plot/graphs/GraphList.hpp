#pragma once

/// @file GraphList.hpp
/// @brief The ordered collection of graphs shown on the plot.

#include "plot/graphs/Graph.hpp"

#include <string>
#include <vector>

namespace gc::plot {

/// Owns all graphs. New graphs get a unique id and the next palette color.
class GraphList {
public:
    using iterator = std::vector<Graph>::iterator;              ///< goes over the graphs in list order
    using const_iterator = std::vector<Graph>::const_iterator;  ///< the same, read-only

    /// Appends a graph and returns it. The reference is valid until the
    /// list is modified again.
    Graph& add(std::string source = {});

    /// Removes the graph at @p index (no-op if out of range).
    void remove_at(std::size_t index);

    [[nodiscard]] std::size_t size() const { return m_graphs.size(); }  ///< how many graphs there are
    [[nodiscard]] bool empty() const { return m_graphs.empty(); }       ///< true if there are none

    /// @name Access by index
    /// @{

    /// The graph at @p index, which must be less than size().
    [[nodiscard]] Graph& operator[](std::size_t index) { return m_graphs[index]; }
    [[nodiscard]] const Graph& operator[](std::size_t index) const { return m_graphs[index]; }
    /// @}

    /// @name Iteration
    /// @{

    /// Iteration in list order, for range-based `for`.
    [[nodiscard]] iterator begin() { return m_graphs.begin(); }
    [[nodiscard]] iterator end() { return m_graphs.end(); }
    [[nodiscard]] const_iterator begin() const { return m_graphs.begin(); }
    [[nodiscard]] const_iterator end() const { return m_graphs.end(); }
    /// @}

private:
    std::vector<Graph> m_graphs;
    GraphId m_next_id = 1;
    std::size_t m_next_color = 0;
};

}  // namespace gc::plot
