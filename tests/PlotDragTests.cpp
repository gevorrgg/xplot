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
    PlotDragTest() { viewport.set_canvas({{0.0f, 0.0f}, {800.0f, 600.0f}}); }

    /// Where the dragged basis is heading.
    [[nodiscard]] Vec2d i_tip() const { return basis.target().i(); }

    Viewport viewport;
    AnimatedBasis basis;
    PlotDrag drag{viewport, basis};
};

}  // namespace

TEST_F(PlotDragTest, PansTheViewWithTheMouse) {
    drag.begin({200.0f, 200.0f}, std::nullopt);
    EXPECT_TRUE(drag.is_panning());
    drag.move_to({230.0f, 190.0f}, true);
    drag.move_to({250.0f, 180.0f}, true);
    const sf::Vector2f origin = viewport.to_screen({0.0, 0.0});
    EXPECT_NEAR(origin.x, 450.0f, 1e-3);
    EXPECT_NEAR(origin.y, 280.0f, 1e-3);
}

TEST_F(PlotDragTest, NothingSticksToTheMouseAfterTheEnd) {
    drag.move_to({10.0f, 10.0f}, true);  // not begun
    drag.begin({200.0f, 200.0f}, std::nullopt);
    drag.end();  // released, or the window lost focus
    EXPECT_FALSE(drag.is_panning());
    drag.move_to({300.0f, 300.0f}, true);
    EXPECT_NEAR(viewport.to_screen({0.0, 0.0}).x, 400.0f, 1e-3);

    drag.begin({500.0f, 300.0f}, BasisVector::I);
    drag.end();
    EXPECT_FALSE(drag.vector());
    drag.move_to({600.0f, 300.0f}, true);
    EXPECT_DOUBLE_EQ(i_tip().x, 1.0);
}

TEST_F(PlotDragTest, VectorKeepsTheOffsetItWasGrabbedAt) {
    drag.begin({504.0f, 303.0f}, BasisVector::I);  // a little off the tip
    EXPECT_EQ(drag.vector(), BasisVector::I);
    EXPECT_FALSE(drag.is_panning());
    drag.move_to({504.0f, 303.0f}, false);
    EXPECT_NEAR(i_tip().x, 1.0, 1e-6);
    drag.move_to({541.0f, 290.0f}, false);
    EXPECT_NEAR(i_tip().x, 1.37, 1e-6);
    EXPECT_NEAR(i_tip().y, 0.13, 1e-6);
    EXPECT_NEAR(viewport.to_screen({0.0, 0.0}).x, 400.0f, 1e-3);  // the view stays
}

TEST_F(PlotDragTest, VectorSnapsOnlyNearRoundValues) {
    drag.begin({500.0f, 300.0f}, BasisVector::I);
    drag.move_to({597.0f, 303.0f}, true);
    EXPECT_DOUBLE_EQ(i_tip().x, 2.0);
    EXPECT_DOUBLE_EQ(i_tip().y, 0.0);
    drag.move_to({597.0f, 303.0f}, false);
    EXPECT_NEAR(i_tip().x, 1.97, 1e-6);
}
