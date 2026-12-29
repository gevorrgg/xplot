#include "plot/graphs/GraphList.hpp"

#include "plot/Palette.hpp"

namespace gc::plot {

Graph& GraphList::add(std::string source) {
    const sf::Color color = plot::graph_colors[m_next_color];
    m_next_color = (m_next_color + 1) % plot::graph_colors.size();
    return m_graphs.emplace_back(m_next_id++, std::move(source), color);
}

void GraphList::remove_at(std::size_t index) {
    if (index < m_graphs.size()) {
        m_graphs.erase(m_graphs.begin() + static_cast<std::ptrdiff_t>(index));
    }
}

}  // namespace gc::plot
