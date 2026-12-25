#include "plot/view/PlotDrag.hpp"

#include <gtest/gtest.h>

using gc::plot::AnimatedBasis;
using gc::plot::BasisVector;
using gc::plot::PlotDrag;
using gc::plot::Vec2d;
using gc::plot::Viewport;

namespace {

/// The origin at (400, 300), 100 pixels per unit: the tip of î at (500, 300).
class PlotDragTest : public testing::Test {
protected:
    PlotDragTest() { viewport.setCanvas({{0.0f, 0.0f}, {800.0f, 600.0f}}); }

    /// Where the dragged basis is heading.
    [[nodiscard]] Vec2d iTip() const { return basis.target().i(); }

    Viewport viewport;
    AnimatedBasis basis;
    PlotDrag drag{viewport, basis};
};

}  // namespace

TEST_F(PlotDragTest, PansTheViewWithTheMouse) {
    drag.begin({200.0f, 200.0f}, std::nullopt);
    EXPECT_TRUE(drag.isPanning());
    drag.moveTo({230.0f, 190.0f}, true);
    drag.moveTo({250.0f, 180.0f}, true);
    const sf::Vector2f origin = viewport.toScreen({0.0, 0.0});
    EXPECT_NEAR(origin.x, 450.0f, 1e-3);
    EXPECT_NEAR(origin.y, 280.0f, 1e-3);
}

TEST_F(PlotDragTest, NothingSticksToTheMouseAfterTheEnd) {
    drag.moveTo({10.0f, 10.0f}, true);  // not begun
    drag.begin({200.0f, 200.0f}, std::nullopt);
    drag.end();  // released, or the window lost focus
    EXPECT_FALSE(drag.isPanning());
    drag.moveTo({300.0f, 300.0f}, true);
    EXPECT_NEAR(viewport.toScreen({0.0, 0.0}).x, 400.0f, 1e-3);

    drag.begin({500.0f, 300.0f}, BasisVector::I);
    drag.end();
    EXPECT_FALSE(drag.vector());
    drag.moveTo({600.0f, 300.0f}, true);
    EXPECT_DOUBLE_EQ(iTip().x, 1.0);
}

TEST_F(PlotDragTest, VectorKeepsTheOffsetItWasGrabbedAt) {
    drag.begin({504.0f, 303.0f}, BasisVector::I);  // a little off the tip
    EXPECT_EQ(drag.vector(), BasisVector::I);
    EXPECT_FALSE(drag.isPanning());
    drag.moveTo({504.0f, 303.0f}, false);
    EXPECT_NEAR(iTip().x, 1.0, 1e-6);
    drag.moveTo({541.0f, 290.0f}, false);
    EXPECT_NEAR(iTip().x, 1.37, 1e-6);
    EXPECT_NEAR(iTip().y, 0.13, 1e-6);
    EXPECT_NEAR(viewport.toScreen({0.0, 0.0}).x, 400.0f, 1e-3);  // the view stays
}

TEST_F(PlotDragTest, VectorSnapsOnlyNearRoundValues) {
    drag.begin({500.0f, 300.0f}, BasisVector::I);
    drag.moveTo({597.0f, 303.0f}, true);
    EXPECT_DOUBLE_EQ(iTip().x, 2.0);
    EXPECT_DOUBLE_EQ(iTip().y, 0.0);
    drag.moveTo({597.0f, 303.0f}, false);
    EXPECT_NEAR(iTip().x, 1.97, 1e-6);
}
