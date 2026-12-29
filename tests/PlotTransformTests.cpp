#include "plot/Picking.hpp"
#include "plot/curves/CurveSampler.hpp"
#include "plot/view/PlotTransform.hpp"

#include <gtest/gtest.h>

#include <cmath>

using gc::plot::Basis;
using gc::plot::BasisVector;
using gc::plot::Graph;
using gc::plot::PlotTransform;
using gc::plot::Vec2d;
using gc::plot::Viewport;

namespace {

/// A 800×600 canvas at the default scale (100 px per unit), origin in the
/// middle, with a configurable basis.
class PlotTransformTest : public testing::Test {
protected:
    PlotTransformTest() { viewport.set_canvas({{0.0f, 0.0f}, {800.0f, 600.0f}}); }

    void use_basis(Vec2d i, Vec2d j) { basis = Basis::make(i, j).value(); }

    Viewport viewport;
    Basis basis;
    PlotTransform transform{viewport, basis};
};

}  // namespace

TEST_F(PlotTransformTest, StandardBasisMatchesTheViewport) {
    for (const Vec2d point : {Vec2d{0.0, 0.0}, Vec2d{1.5, -2.0}, Vec2d{-3.0, 2.5}}) {
        EXPECT_EQ(transform.to_screen(point), viewport.to_screen(point));
    }
    const auto range = transform.visible_range();
    const auto bounds = viewport.visible_bounds();
    EXPECT_DOUBLE_EQ(range.u_min, bounds.left);
    EXPECT_DOUBLE_EQ(range.u_max, bounds.right);
    EXPECT_DOUBLE_EQ(range.v_min, bounds.bottom);
    EXPECT_DOUBLE_EQ(range.v_max, bounds.top);
}

TEST_F(PlotTransformTest, BasisVectorsAppearAtTheirStandardPositions) {
    use_basis({1.0, 1.0}, {-1.0, 2.0});
    // (1, 0) in basis coordinates is the tip of î = (1, 1): 100 px right, 100 px up.
    EXPECT_EQ(transform.to_screen({1.0, 0.0}), sf::Vector2f(500.0f, 200.0f));
    EXPECT_EQ(gc::plot::locate_basis_vector_tip(transform, BasisVector::J),
              sf::Vector2f(300.0f, 100.0f));
}

TEST_F(PlotTransformTest, ToCoordinatesInvertsToScreen) {
    use_basis({0.8, -0.3}, {0.5, 1.2});
    const Vec2d point{1.25, -0.75};
    const Vec2d back = transform.to_coordinates(transform.to_screen(point));
    EXPECT_NEAR(back.x, point.x, 1e-5);
    EXPECT_NEAR(back.y, point.y, 1e-5);
}

TEST_F(PlotTransformTest, ScreenDeltaIsTheLinearPart) {
    use_basis({2.0, 0.5}, {-0.5, 1.0});
    const Vec2d point{0.3, -0.2};
    const Vec2d step{1.5, 2.0};
    const Vec2d moved = transform.to_screen_exact(point + step) - transform.to_screen_exact(point);
    const Vec2d delta = transform.screen_delta(step);
    EXPECT_NEAR(moved.x, delta.x, 1e-9);
    EXPECT_NEAR(moved.y, delta.y, 1e-9);
}

TEST_F(PlotTransformTest, VisibleRangeContainsEveryVisiblePoint) {
    use_basis({1.0, 0.0}, {1.0, 1.0});
    const auto range = transform.visible_range();
    for (float x = 0.0f; x <= 800.0f; x += 50.0f) {
        for (float y = 0.0f; y <= 600.0f; y += 50.0f) {
            const Vec2d coordinates = transform.to_coordinates({x, y});
            EXPECT_GE(coordinates.x, range.u_min - 1e-9);
            EXPECT_LE(coordinates.x, range.u_max + 1e-9);
            EXPECT_GE(coordinates.y, range.v_min - 1e-9);
            EXPECT_LE(coordinates.y, range.v_max + 1e-9);
        }
    }
}

TEST_F(PlotTransformTest, LineSpacingOnScreen) {
    use_basis({1.0, 0.0}, {1.0, 1.0});
    EXPECT_NEAR(transform.pixels_per_unit_u(), 100.0, 1e-9);
    EXPECT_NEAR(transform.pixels_between_u_lines(), 100.0 / std::sqrt(2.0), 1e-9);
    EXPECT_NEAR(transform.pixels_between_v_lines(), 100.0, 1e-9);
}

TEST_F(PlotTransformTest, GraphOfZeroIsTheUAxis) {
    // y = 0 is the set of points u·î: a line through the origin along î.
    use_basis({1.0, 0.5}, {-0.2, 1.0});
    const Graph zero(1, "0", sf::Color::Red);
    const auto pieces = gc::plot::sample_curve(zero, transform);
    ASSERT_EQ(pieces.size(), 1u);

    const sf::Vector2f origin = transform.to_screen({0.0, 0.0});
    const sf::Vector2f direction = transform.to_screen({1.0, 0.0}) - origin;
    for (const sf::Vector2f point : pieces.front()) {
        const float off_axis = (point - origin).cross(direction) / direction.length();
        EXPECT_NEAR(off_axis, 0.0f, 0.05f);
    }
}

TEST_F(PlotTransformTest, SwappedAxesShowTheInverseFunction) {
    // With î = (0, 1), ĵ = (1, 0) the point (x, x²) lies at (x², x) in
    // standard coordinates: the parabola opens to the right.
    use_basis({0.0, 1.0}, {1.0, 0.0});
    const Graph square(1, "x^2", sf::Color::Red);
    const auto pieces = gc::plot::sample_curve(square, transform);
    ASSERT_FALSE(pieces.empty());

    for (const auto& piece : pieces) {
        for (const sf::Vector2f point : piece) {
            const Vec2d world = viewport.to_world(point);
            if (std::abs(world.y) > 3.0) continue;  // clamped beyond the canvas
            EXPECT_NEAR(world.x, world.y * world.y, 1e-3);
        }
    }
}

TEST_F(PlotTransformTest, PickingReportsBasisCoordinates) {
    use_basis({1.0, 0.0}, {1.0, 1.0});
    gc::plot::GraphList graphs;
    graphs.add("x^2");

    // The point (1, 1) of y = x² lies at î + ĵ = (2, 1).
    const sf::Vector2f on_curve = transform.to_screen({1.0, 1.0});
    const auto picked =
        gc::plot::find_curve_point_near(graphs, transform, on_curve + sf::Vector2f(0.0f, 3.0f));
    ASSERT_TRUE(picked);
    EXPECT_NEAR(picked->coordinates.x, 1.0, 0.05);
    EXPECT_NEAR(picked->coordinates.y, picked->coordinates.x * picked->coordinates.x, 1e-9);
    EXPECT_NEAR(viewport.to_world(picked->screen).x, 2.0, 0.05);
}

TEST_F(PlotTransformTest, FindsTheBasisHandleUnderTheCursor) {
    const sf::Vector2f i_tip = gc::plot::locate_basis_vector_tip(transform, BasisVector::I);
    EXPECT_EQ(gc::plot::find_basis_handle_near(transform, i_tip + sf::Vector2f(4.0f, 3.0f), 10.0f),
              BasisVector::I);
    EXPECT_FALSE(
        gc::plot::find_basis_handle_near(transform, i_tip + sf::Vector2f(30.0f, 0.0f), 10.0f));
}

TEST_F(PlotTransformTest, LineSpacingFollowsAnisotropicZoom) {
    // Stretch only X: sx = 200, sy = 100 px per unit.
    viewport.zoom_immediately({400.0f, 300.0f}, Vec2d{2.0, 1.0});

    EXPECT_NEAR(transform.pixels_per_unit_u(), 200.0, 1e-9);
    EXPECT_NEAR(transform.pixels_between_u_lines(), 200.0, 1e-9);
    EXPECT_NEAR(transform.pixels_between_v_lines(), 100.0, 1e-9);

    // Sheared basis: ĵ = (1, 1) lands on screen as (200, −100), so the
    // u-lines tilt and their spacing is the distance from î's tip (200, 0)
    // to the line through the origin along (2, −1): 200 / √5.
    use_basis({1.0, 0.0}, {1.0, 1.0});
    EXPECT_NEAR(transform.pixels_between_u_lines(), 200.0 / std::sqrt(5.0), 1e-9);
    EXPECT_NEAR(transform.pixels_between_v_lines(), 100.0, 1e-9);
}

TEST_F(PlotTransformTest, ToCoordinatesInvertsToScreenUnderAnisotropicZoom) {
    viewport.zoom_immediately({250.0f, 120.0f}, Vec2d{0.3, 5.0});
    use_basis({2.0, 0.5}, {-0.4, 1.5});
    const Vec2d uv{0.37, -1.25};
    const Vec2d back = transform.to_coordinates(transform.to_screen(uv));
    EXPECT_NEAR(back.x, uv.x, 1e-4);
    EXPECT_NEAR(back.y, uv.y, 1e-4);
}
