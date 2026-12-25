#include "plot/graphs/GraphList.hpp"

#include "plot/Palette.hpp"

namespace gc::plot {

Graph& GraphList::add(std::string source) {
    const sf::Color color = kGraphColors[m_nextColor];
    m_nextColor = (m_nextColor + 1) % kGraphColors.size();
    return m_graphs.emplace_back(m_nextId++, std::move(source), color);
}

void GraphList::removeAt(std::size_t index) {
    if (index < m_graphs.size()) {
        m_graphs.erase(m_graphs.begin() + static_cast<std::ptrdiff_t>(index));
    }
}

}  // namespace gc::plot
