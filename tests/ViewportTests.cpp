#include "plot/view/Viewport.hpp"

#include <gtest/gtest.h>

using gc::plot::Viewport;

namespace {

class ViewportTest : public testing::Test {
protected:
    ViewportTest() { viewport.set_canvas({{100.0f, 0.0f}, {800.0f, 600.0f}}); }

    Viewport viewport;
};

}  // namespace

TEST_F(ViewportTest, OriginStartsAtCanvasCentre) {
    const sf::Vector2f origin = viewport.to_screen({0.0, 0.0});
    EXPECT_FLOAT_EQ(origin.x, 500.0f);
    EXPECT_FLOAT_EQ(origin.y, 300.0f);
}

TEST_F(ViewportTest, WorldYPointsUpScreenYPointsDown) {
    EXPECT_LT(viewport.to_screen_y(1.0), viewport.to_screen_y(0.0));
    EXPECT_GT(viewport.to_screen_x(1.0), viewport.to_screen_x(0.0));
}

TEST_F(ViewportTest, ToWorldInvertsToScreen) {
    const gc::plot::Vec2d world = viewport.to_world(viewport.to_screen({1.5, -2.25}));
    EXPECT_NEAR(world.x, 1.5, 1e-6);
    EXPECT_NEAR(world.y, -2.25, 1e-6);
}

TEST_F(ViewportTest, PanningMovesContentWithTheMouse) {
    const sf::Vector2f before = viewport.to_screen({1.0, 1.0});
    viewport.pan({30.0f, -20.0f});
    const sf::Vector2f after = viewport.to_screen({1.0, 1.0});
    EXPECT_NEAR(after.x - before.x, 30.0, 1e-4);
    EXPECT_NEAR(after.y - before.y, -20.0, 1e-4);
}

TEST_F(ViewportTest, ZoomKeepsPointUnderCursorInPlace) {
    const sf::Vector2f anchor{650.0f, 200.0f};
    const gc::plot::Vec2d anchored = viewport.to_world(anchor);

    viewport.zoom(anchor, 1.6);
    for (int frame = 0; frame < 120; ++frame) viewport.update(1.0 / 60.0);

    EXPECT_GT(viewport.scale().x, Viewport::default_logical_scale);
    EXPECT_GT(viewport.scale().y, Viewport::default_logical_scale);
    const sf::Vector2f after = viewport.to_screen(anchored);
    EXPECT_NEAR(after.x, anchor.x, 0.05);
    EXPECT_NEAR(after.y, anchor.y, 0.05);
}

TEST_F(ViewportTest, ZoomFactorsAccumulateAndReachTheTarget) {
    viewport.zoom(viewport.focus_center(), 2.0);
    viewport.zoom(viewport.focus_center(), 1.5);
    for (int frame = 0; frame < 300; ++frame) viewport.update(1.0 / 60.0);
    EXPECT_NEAR(viewport.scale().x, Viewport::default_logical_scale * 3.0, 1e-6);
    EXPECT_NEAR(viewport.scale().y, Viewport::default_logical_scale * 3.0, 1e-6);
}

TEST_F(ViewportTest, InvalidZoomFactorsAreIgnored) {
    viewport.zoom(viewport.focus_center(), 0.0);
    viewport.zoom(viewport.focus_center(), -2.0);
    viewport.update(1.0);
    EXPECT_DOUBLE_EQ(viewport.scale().x, Viewport::default_logical_scale);
    EXPECT_DOUBLE_EQ(viewport.scale().y, Viewport::default_logical_scale);
}

TEST_F(ViewportTest, ResetReturnsToDefaultView) {
    viewport.pan({123.0f, 45.0f});
    viewport.zoom({300.0f, 300.0f}, 0.5);
    viewport.update(1.0);
    viewport.reset();
    EXPECT_DOUBLE_EQ(viewport.scale().x, Viewport::default_logical_scale);
    EXPECT_DOUBLE_EQ(viewport.scale().y, Viewport::default_logical_scale);
    EXPECT_NEAR(viewport.to_screen_x(0.0), 500.0, 1e-9);
}

TEST_F(ViewportTest, ImmediateZoomAppliesAtOnceAroundTheAnchor) {
    const sf::Vector2f anchor{300.0f, 450.0f};
    const gc::plot::Vec2d anchored = viewport.to_world(anchor);

    viewport.zoom_immediately(anchor, 2.0);

    EXPECT_DOUBLE_EQ(viewport.scale().x, Viewport::default_logical_scale * 2.0);
    EXPECT_DOUBLE_EQ(viewport.scale().y, Viewport::default_logical_scale * 2.0);
    const sf::Vector2f after = viewport.to_screen(anchored);
    EXPECT_NEAR(after.x, anchor.x, 1e-3);
    EXPECT_NEAR(after.y, anchor.y, 1e-3);

    viewport.update(1.0);  // nothing left to animate
    EXPECT_DOUBLE_EQ(viewport.scale().x, Viewport::default_logical_scale * 2.0);
    EXPECT_DOUBLE_EQ(viewport.scale().y, Viewport::default_logical_scale * 2.0);
}

TEST_F(ViewportTest, ZoomingOnlyXKeepsTheYScale) {
    viewport.zoom_immediately({300.0f, 200.0f}, gc::plot::Vec2d{2.0, 1.0});
    EXPECT_DOUBLE_EQ(viewport.scale().x, Viewport::default_logical_scale * 2.0);
    EXPECT_DOUBLE_EQ(viewport.scale().y, Viewport::default_logical_scale);
}

TEST_F(ViewportTest, AnisotropicZoomKeepsTheAnchorFixed) {
    const sf::Vector2f anchor{320.0f, 150.0f};
    const gc::plot::Vec2d before = viewport.to_world(anchor);
    viewport.zoom_immediately(anchor, gc::plot::Vec2d{3.0, 0.5});
    const sf::Vector2f after = viewport.to_screen(before);
    EXPECT_NEAR(after.x, anchor.x, 1e-3);
    EXPECT_NEAR(after.y, anchor.y, 1e-3);
}

TEST_F(ViewportTest, AnimatedAnisotropicZoomReachesBothTargets) {
    viewport.zoom({500.0f, 300.0f}, gc::plot::Vec2d{1.0, 4.0});
    viewport.update(10.0);
    EXPECT_NEAR(viewport.scale().x, Viewport::default_logical_scale, 1e-9);
    EXPECT_NEAR(viewport.scale().y, Viewport::default_logical_scale * 4.0, 1e-6);
}

TEST_F(ViewportTest, ChangingTheFocusKeepsEverythingInPlace) {
    // A sidebar sliding away widens the focus; nothing on screen may move.
    viewport.pan({37.0f, -12.0f});
    const gc::plot::Vec2d point{1.25, -0.5};
    const sf::Vector2f before = viewport.to_screen(point);

    viewport.set_canvas({{0.0f, 0.0f}, {900.0f, 600.0f}}, {{300.0f, 0.0f}, {600.0f, 600.0f}});
    const sf::Vector2f after = viewport.to_screen(point);
    EXPECT_NEAR(after.x, before.x, 1e-3);
    EXPECT_NEAR(after.y, before.y, 1e-3);

    // reset() still centres the origin in the (new) focus.
    viewport.reset();
    const sf::Vector2f origin = viewport.to_screen({0.0, 0.0});
    EXPECT_FLOAT_EQ(origin.x, 600.0f);
    EXPECT_FLOAT_EQ(origin.y, 300.0f);
}

TEST_F(ViewportTest, AResizedWindowKeepsTheCentreInTheMiddle) {
    // Going full screen: what was in the middle of the plot stays there.
    viewport.pan({37.0f, -12.0f});
    const sf::Vector2f middle = viewport.to_screen(viewport.to_world({500.0f, 300.0f}));
    const gc::plot::Vec2d centre = viewport.to_world(middle);

    using Keep = gc::plot::Viewport::Keep;
    viewport.set_canvas({{0.0f, 0.0f}, {1600.0f, 1000.0f}}, {{300.0f, 0.0f}, {1300.0f, 1000.0f}},
                        Keep::Centre);
    const sf::Vector2f after = viewport.to_screen(centre);
    EXPECT_NEAR(after.x, 950.0f, 1e-3);
    EXPECT_NEAR(after.y, 500.0f, 1e-3);
}

TEST_F(ViewportTest, IsAnimatingUntilTheZoomArrives) {
    EXPECT_FALSE(viewport.is_animating());
    viewport.zoom({100.0f, 100.0f}, 2.0);
    EXPECT_TRUE(viewport.is_animating());
    for (int i = 0; i < 120; ++i) viewport.update(1.0 / 60.0);
    EXPECT_FALSE(viewport.is_animating());
}

TEST_F(ViewportTest, AnotherPixelScaleShowsTheSamePartOfThePlane) {
    viewport.pan({37.0f, -12.0f});
    viewport.zoom_immediately({100.0f, 100.0f}, 1.7);
    const sf::FloatRect canvas = viewport.canvas();
    const gc::plot::WorldBounds before = viewport.visible_bounds();

    viewport.set_pixel_scale(2.0);
    viewport.set_canvas({canvas.position * 2.0f, canvas.size * 2.0f},
                        gc::plot::Viewport::Keep::Centre);
    const gc::plot::WorldBounds after = viewport.visible_bounds();
    EXPECT_NEAR(after.left, before.left, 1e-6);
    EXPECT_NEAR(after.right, before.right, 1e-6);
    EXPECT_NEAR(after.top, before.top, 1e-6);
    EXPECT_NEAR(after.bottom, before.bottom, 1e-6);
    EXPECT_FALSE(viewport.is_animating());
    EXPECT_DOUBLE_EQ(viewport.default_scale(), 2.0 * gc::plot::Viewport::default_logical_scale);
}
