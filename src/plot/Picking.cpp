#include "plot/Picking.hpp"

#include <cmath>

namespace gc::plot {

std::optional<CurvePoint> findCurvePointNear(const GraphList& graphs, const Viewport& viewport,
                                             sf::Vector2f cursor, float maxDistance) {
    std::optional<CurvePoint> best;
    float bestDistance = maxDistance;

    // Check every pixel column within reach: on steep curves the nearest
    // point is not straight above or below the cursor.
    const int reach = static_cast<int>(std::ceil(maxDistance));

    for (const Graph& graph : graphs) {
        if (!graph.isPlottable()) continue;

        for (int dx = -reach; dx <= reach; ++dx) {
            const double worldX = viewport.toWorldX(cursor.x + static_cast<float>(dx));
            const double worldY = graph.evaluate(worldX);
            if (!std::isfinite(worldY)) continue;

            const sf::Vector2f screen = viewport.toScreen({worldX, worldY});
            const float distance = (screen - cursor).length();
            if (distance < bestDistance) {
                bestDistance = distance;
                best = CurvePoint{graph.id(), graph.color(), {worldX, worldY}, screen};
            }
        }
    }
    return best;
}

}  // namespace gc::plot
