#include "plot/view/Viewport.hpp"

#include <gtest/gtest.h>

using gc::plot::Viewport;

namespace {

class ViewportTest : public testing::Test {
protected:
    ViewportTest() { viewport.setCanvas({{100.0f, 0.0f}, {800.0f, 600.0f}}); }

    Viewport viewport;
};

}  // namespace

TEST_F(ViewportTest, OriginStartsAtCanvasCentre) {
    const sf::Vector2f origin = viewport.toScreen({0.0, 0.0});
    EXPECT_FLOAT_EQ(origin.x, 500.0f);
    EXPECT_FLOAT_EQ(origin.y, 300.0f);
}

TEST_F(ViewportTest, WorldYPointsUpScreenYPointsDown) {
    EXPECT_LT(viewport.toScreenY(1.0), viewport.toScreenY(0.0));
    EXPECT_GT(viewport.toScreenX(1.0), viewport.toScreenX(0.0));
}

TEST_F(ViewportTest, ToWorldInvertsToScreen) {
    const gc::plot::Vec2d world = viewport.toWorld(viewport.toScreen({1.5, -2.25}));
    EXPECT_NEAR(world.x, 1.5, 1e-6);
    EXPECT_NEAR(world.y, -2.25, 1e-6);
}

TEST_F(ViewportTest, PanningMovesContentWithTheMouse) {
    const sf::Vector2f before = viewport.toScreen({1.0, 1.0});
    viewport.pan({30.0f, -20.0f});
    const sf::Vector2f after = viewport.toScreen({1.0, 1.0});
    EXPECT_NEAR(after.x - before.x, 30.0, 1e-4);
    EXPECT_NEAR(after.y - before.y, -20.0, 1e-4);
}

TEST_F(ViewportTest, ZoomKeepsPointUnderCursorInPlace) {
    const sf::Vector2f anchor{650.0f, 200.0f};
    const gc::plot::Vec2d anchored = viewport.toWorld(anchor);

    viewport.zoom(anchor, 1.6);
    for (int frame = 0; frame < 120; ++frame) viewport.update(1.0 / 60.0);

    EXPECT_GT(viewport.scale().x, Viewport::kDefaultScale);
    EXPECT_GT(viewport.scale().y, Viewport::kDefaultScale);
    const sf::Vector2f after = viewport.toScreen(anchored);
    EXPECT_NEAR(after.x, anchor.x, 0.05);
    EXPECT_NEAR(after.y, anchor.y, 0.05);
}

TEST_F(ViewportTest, ZoomFactorsAccumulateAndReachTheTarget) {
    viewport.zoom(viewport.focusCenter(), 2.0);
    viewport.zoom(viewport.focusCenter(), 1.5);
    for (int frame = 0; frame < 300; ++frame) viewport.update(1.0 / 60.0);
    EXPECT_NEAR(viewport.scale().x, Viewport::kDefaultScale * 3.0, 1e-6);
    EXPECT_NEAR(viewport.scale().y, Viewport::kDefaultScale * 3.0, 1e-6);
}

TEST_F(ViewportTest, InvalidZoomFactorsAreIgnored) {
    viewport.zoom(viewport.focusCenter(), 0.0);
    viewport.zoom(viewport.focusCenter(), -2.0);
    viewport.update(1.0);
    EXPECT_DOUBLE_EQ(viewport.scale().x, Viewport::kDefaultScale);
    EXPECT_DOUBLE_EQ(viewport.scale().y, Viewport::kDefaultScale);
}

TEST_F(ViewportTest, ResetReturnsToDefaultView) {
    viewport.pan({123.0f, 45.0f});
    viewport.zoom({300.0f, 300.0f}, 0.5);
    viewport.update(1.0);
    viewport.reset();
    EXPECT_DOUBLE_EQ(viewport.scale().x, Viewport::kDefaultScale);
    EXPECT_DOUBLE_EQ(viewport.scale().y, Viewport::kDefaultScale);
    EXPECT_NEAR(viewport.toScreenX(0.0), 500.0, 1e-9);
}

TEST_F(ViewportTest, ImmediateZoomAppliesAtOnceAroundTheAnchor) {
    const sf::Vector2f anchor{300.0f, 450.0f};
    const gc::plot::Vec2d anchored = viewport.toWorld(anchor);

    viewport.zoomImmediately(anchor, 2.0);

    EXPECT_DOUBLE_EQ(viewport.scale().x, Viewport::kDefaultScale * 2.0);
    EXPECT_DOUBLE_EQ(viewport.scale().y, Viewport::kDefaultScale * 2.0);
    const sf::Vector2f after = viewport.toScreen(anchored);
    EXPECT_NEAR(after.x, anchor.x, 1e-3);
    EXPECT_NEAR(after.y, anchor.y, 1e-3);

    viewport.update(1.0);  // nothing left to animate
    EXPECT_DOUBLE_EQ(viewport.scale().x, Viewport::kDefaultScale * 2.0);
    EXPECT_DOUBLE_EQ(viewport.scale().y, Viewport::kDefaultScale * 2.0);
}

TEST_F(ViewportTest, ZoomingOnlyXKeepsTheYScale) {
    viewport.zoomImmediately({300.0f, 200.0f}, gc::plot::Vec2d{2.0, 1.0});
    EXPECT_DOUBLE_EQ(viewport.scale().x, Viewport::kDefaultScale * 2.0);
    EXPECT_DOUBLE_EQ(viewport.scale().y, Viewport::kDefaultScale);
}

TEST_F(ViewportTest, AnisotropicZoomKeepsTheAnchorFixed) {
    const sf::Vector2f anchor{320.0f, 150.0f};
    const gc::plot::Vec2d before = viewport.toWorld(anchor);
    viewport.zoomImmediately(anchor, gc::plot::Vec2d{3.0, 0.5});
    const sf::Vector2f after = viewport.toScreen(before);
    EXPECT_NEAR(after.x, anchor.x, 1e-3);
    EXPECT_NEAR(after.y, anchor.y, 1e-3);
}

TEST_F(ViewportTest, AnimatedAnisotropicZoomReachesBothTargets) {
    viewport.zoom({500.0f, 300.0f}, gc::plot::Vec2d{1.0, 4.0});
    viewport.update(10.0);
    EXPECT_NEAR(viewport.scale().x, Viewport::kDefaultScale, 1e-9);
    EXPECT_NEAR(viewport.scale().y, Viewport::kDefaultScale * 4.0, 1e-6);
}

TEST_F(ViewportTest, ChangingTheFocusKeepsEverythingInPlace) {
    // A sidebar sliding away widens the focus; nothing on screen may move.
    viewport.pan({37.0f, -12.0f});
    const gc::plot::Vec2d point{1.25, -0.5};
    const sf::Vector2f before = viewport.toScreen(point);

    viewport.setCanvas({{0.0f, 0.0f}, {900.0f, 600.0f}}, {{300.0f, 0.0f}, {600.0f, 600.0f}});
    const sf::Vector2f after = viewport.toScreen(point);
    EXPECT_NEAR(after.x, before.x, 1e-3);
    EXPECT_NEAR(after.y, before.y, 1e-3);

    // reset() still centres the origin in the (new) focus.
    viewport.reset();
    const sf::Vector2f origin = viewport.toScreen({0.0, 0.0});
    EXPECT_FLOAT_EQ(origin.x, 600.0f);
    EXPECT_FLOAT_EQ(origin.y, 300.0f);
}

TEST_F(ViewportTest, AResizedWindowKeepsTheCentreInTheMiddle) {
    // Going full screen: what was in the middle of the plot stays there.
    viewport.pan({37.0f, -12.0f});
    const sf::Vector2f middle = viewport.toScreen(viewport.toWorld({500.0f, 300.0f}));
    const gc::plot::Vec2d centre = viewport.toWorld(middle);

    using Keep = gc::plot::Viewport::Keep;
    viewport.setCanvas({{0.0f, 0.0f}, {1600.0f, 1000.0f}}, {{300.0f, 0.0f}, {1300.0f, 1000.0f}}, Keep::Centre);
    const sf::Vector2f after = viewport.toScreen(centre);
    EXPECT_NEAR(after.x, 950.0f, 1e-3);
    EXPECT_NEAR(after.y, 500.0f, 1e-3);
}

TEST_F(ViewportTest, IsAnimatingUntilTheZoomArrives) {
    EXPECT_FALSE(viewport.isAnimating());
    viewport.zoom({100.0f, 100.0f}, 2.0);
    EXPECT_TRUE(viewport.isAnimating());
    for (int i = 0; i < 120; ++i) viewport.update(1.0 / 60.0);
    EXPECT_FALSE(viewport.isAnimating());
}

TEST_F(ViewportTest, AnotherPixelScaleShowsTheSamePartOfThePlane) {
    viewport.pan({37.0f, -12.0f});
    viewport.zoomImmediately({100.0f, 100.0f}, 1.7);
    const sf::FloatRect canvas = viewport.canvas();
    const gc::plot::WorldBounds before = viewport.visibleBounds();

    viewport.setPixelScale(2.0);
    viewport.setCanvas({canvas.position * 2.0f, canvas.size * 2.0f}, gc::plot::Viewport::Keep::Centre);
    const gc::plot::WorldBounds after = viewport.visibleBounds();
    EXPECT_NEAR(after.left, before.left, 1e-6);
    EXPECT_NEAR(after.right, before.right, 1e-6);
    EXPECT_NEAR(after.top, before.top, 1e-6);
    EXPECT_NEAR(after.bottom, before.bottom, 1e-6);
    EXPECT_FALSE(viewport.isAnimating());
    EXPECT_DOUBLE_EQ(viewport.defaultScale(), 2.0 * gc::plot::Viewport::kDefaultScale);
}
