#pragma once

/// @file GraphList.hpp
/// @brief The ordered collection of graphs shown on the plot.

#include "plot/Graph.hpp"

#include <string>
#include <vector>

namespace gc::plot {

/// Owns all graphs. New graphs get a unique id and the next palette color.
class GraphList {
public:
    using iterator = std::vector<Graph>::iterator;
    using const_iterator = std::vector<Graph>::const_iterator;

    /// Appends a graph and returns it. The reference is valid until the
    /// list is modified again.
    Graph& add(std::string source = {});

    /// Removes the graph at @p index (no-op if out of range).
    void removeAt(std::size_t index);

    [[nodiscard]] std::size_t size() const { return m_graphs.size(); }
    [[nodiscard]] bool empty() const { return m_graphs.empty(); }

    [[nodiscard]] Graph& operator[](std::size_t index) { return m_graphs[index]; }
    [[nodiscard]] const Graph& operator[](std::size_t index) const { return m_graphs[index]; }

    [[nodiscard]] iterator begin() { return m_graphs.begin(); }
    [[nodiscard]] iterator end() { return m_graphs.end(); }
    [[nodiscard]] const_iterator begin() const { return m_graphs.begin(); }
    [[nodiscard]] const_iterator end() const { return m_graphs.end(); }

private:
    std::vector<Graph> m_graphs;
    GraphId m_nextId = 1;
    std::size_t m_nextColor = 0;
};

}  // namespace gc::plot
