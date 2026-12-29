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
    PlotTransformTest() { viewport.setCanvas({{0.0f, 0.0f}, {800.0f, 600.0f}}); }

    void useBasis(Vec2d i, Vec2d j) { basis = Basis::make(i, j).value(); }

    Viewport viewport;
    Basis basis;
    PlotTransform transform{viewport, basis};
};

}  // namespace

TEST_F(PlotTransformTest, StandardBasisMatchesTheViewport) {
    for (const Vec2d p : {Vec2d{0.0, 0.0}, Vec2d{1.5, -2.0}, Vec2d{-3.0, 2.5}}) {
        EXPECT_EQ(transform.toScreen(p), viewport.toScreen(p));
    }
    const auto range = transform.visibleRange();
    const auto bounds = viewport.visibleBounds();
    EXPECT_DOUBLE_EQ(range.uMin, bounds.left);
    EXPECT_DOUBLE_EQ(range.uMax, bounds.right);
    EXPECT_DOUBLE_EQ(range.vMin, bounds.bottom);
    EXPECT_DOUBLE_EQ(range.vMax, bounds.top);
}

TEST_F(PlotTransformTest, BasisVectorsAppearAtTheirStandardPositions) {
    useBasis({1.0, 1.0}, {-1.0, 2.0});
    // (1, 0) in basis coordinates is the tip of î = (1, 1): 100 px right, 100 px up.
    EXPECT_EQ(transform.toScreen({1.0, 0.0}), sf::Vector2f(500.0f, 200.0f));
    EXPECT_EQ(gc::plot::locate_basis_vector_tip(transform, BasisVector::J),
              sf::Vector2f(300.0f, 100.0f));
}

TEST_F(PlotTransformTest, ToCoordinatesInvertsToScreen) {
    useBasis({0.8, -0.3}, {0.5, 1.2});
    const Vec2d p{1.25, -0.75};
    const Vec2d back = transform.toCoordinates(transform.toScreen(p));
    EXPECT_NEAR(back.x, p.x, 1e-5);
    EXPECT_NEAR(back.y, p.y, 1e-5);
}

TEST_F(PlotTransformTest, ScreenDeltaIsTheLinearPart) {
    useBasis({2.0, 0.5}, {-0.5, 1.0});
    const Vec2d p{0.3, -0.2};
    const Vec2d step{1.5, 2.0};
    const Vec2d moved = transform.toScreenExact(p + step) - transform.toScreenExact(p);
    const Vec2d delta = transform.screenDelta(step);
    EXPECT_NEAR(moved.x, delta.x, 1e-9);
    EXPECT_NEAR(moved.y, delta.y, 1e-9);
}

TEST_F(PlotTransformTest, VisibleRangeContainsEveryVisiblePoint) {
    useBasis({1.0, 0.0}, {1.0, 1.0});
    const auto range = transform.visibleRange();
    for (float x = 0.0f; x <= 800.0f; x += 50.0f) {
        for (float y = 0.0f; y <= 600.0f; y += 50.0f) {
            const Vec2d c = transform.toCoordinates({x, y});
            EXPECT_GE(c.x, range.uMin - 1e-9);
            EXPECT_LE(c.x, range.uMax + 1e-9);
            EXPECT_GE(c.y, range.vMin - 1e-9);
            EXPECT_LE(c.y, range.vMax + 1e-9);
        }
    }
}

TEST_F(PlotTransformTest, LineSpacingOnScreen) {
    useBasis({1.0, 0.0}, {1.0, 1.0});
    EXPECT_NEAR(transform.pixelsPerUnitU(), 100.0, 1e-9);
    EXPECT_NEAR(transform.pixelsBetweenULines(), 100.0 / std::sqrt(2.0), 1e-9);
    EXPECT_NEAR(transform.pixelsBetweenVLines(), 100.0, 1e-9);
}

TEST_F(PlotTransformTest, GraphOfZeroIsTheUAxis) {
    // y = 0 is the set of points u·î: a line through the origin along î.
    useBasis({1.0, 0.5}, {-0.2, 1.0});
    const Graph zero(1, "0", sf::Color::Red);
    const auto pieces = gc::plot::sampleCurve(zero, transform);
    ASSERT_EQ(pieces.size(), 1u);

    const sf::Vector2f origin = transform.toScreen({0.0, 0.0});
    const sf::Vector2f direction = transform.toScreen({1.0, 0.0}) - origin;
    for (const sf::Vector2f point : pieces.front()) {
        const float offAxis = (point - origin).cross(direction) / direction.length();
        EXPECT_NEAR(offAxis, 0.0f, 0.05f);
    }
}

TEST_F(PlotTransformTest, SwappedAxesShowTheInverseFunction) {
    // With î = (0, 1), ĵ = (1, 0) the point (x, x²) lies at (x², x) in
    // standard coordinates: the parabola opens to the right.
    useBasis({0.0, 1.0}, {1.0, 0.0});
    const Graph square(1, "x^2", sf::Color::Red);
    const auto pieces = gc::plot::sampleCurve(square, transform);
    ASSERT_FALSE(pieces.empty());

    for (const auto& piece : pieces) {
        for (const sf::Vector2f point : piece) {
            const Vec2d world = viewport.toWorld(point);
            if (std::abs(world.y) > 3.0) continue;  // clamped beyond the canvas
            EXPECT_NEAR(world.x, world.y * world.y, 1e-3);
        }
    }
}

TEST_F(PlotTransformTest, PickingReportsBasisCoordinates) {
    useBasis({1.0, 0.0}, {1.0, 1.0});
    gc::plot::GraphList graphs;
    graphs.add("x^2");

    // The point (1, 1) of y = x² lies at î + ĵ = (2, 1).
    const sf::Vector2f onCurve = transform.toScreen({1.0, 1.0});
    const auto picked = gc::plot::findCurvePointNear(graphs, transform, onCurve + sf::Vector2f(0.0f, 3.0f));
    ASSERT_TRUE(picked);
    EXPECT_NEAR(picked->coordinates.x, 1.0, 0.05);
    EXPECT_NEAR(picked->coordinates.y, picked->coordinates.x * picked->coordinates.x, 1e-9);
    EXPECT_NEAR(viewport.toWorld(picked->screen).x, 2.0, 0.05);
}

TEST_F(PlotTransformTest, FindsTheBasisHandleUnderTheCursor) {
    const sf::Vector2f iTip = gc::plot::locate_basis_vector_tip(transform, BasisVector::I);
    EXPECT_EQ(gc::plot::findBasisHandleNear(transform, iTip + sf::Vector2f(4.0f, 3.0f), 10.0f),
              BasisVector::I);
    EXPECT_FALSE(gc::plot::findBasisHandleNear(transform, iTip + sf::Vector2f(30.0f, 0.0f), 10.0f));
}

TEST_F(PlotTransformTest, LineSpacingFollowsAnisotropicZoom) {
    // Stretch only X: sx = 200, sy = 100 px per unit.
    viewport.zoomImmediately({400.0f, 300.0f}, Vec2d{2.0, 1.0});

    EXPECT_NEAR(transform.pixelsPerUnitU(), 200.0, 1e-9);
    EXPECT_NEAR(transform.pixelsBetweenULines(), 200.0, 1e-9);
    EXPECT_NEAR(transform.pixelsBetweenVLines(), 100.0, 1e-9);

    // Sheared basis: ĵ = (1, 1) lands on screen as (200, −100), so the
    // u-lines tilt and their spacing is the distance from î's tip (200, 0)
    // to the line through the origin along (2, −1): 200 / √5.
    useBasis({1.0, 0.0}, {1.0, 1.0});
    EXPECT_NEAR(transform.pixelsBetweenULines(), 200.0 / std::sqrt(5.0), 1e-9);
    EXPECT_NEAR(transform.pixelsBetweenVLines(), 100.0, 1e-9);
}

TEST_F(PlotTransformTest, ToCoordinatesInvertsToScreenUnderAnisotropicZoom) {
    viewport.zoomImmediately({250.0f, 120.0f}, Vec2d{0.3, 5.0});
    useBasis({2.0, 0.5}, {-0.4, 1.5});
    const Vec2d uv{0.37, -1.25};
    const Vec2d back = transform.toCoordinates(transform.toScreen(uv));
    EXPECT_NEAR(back.x, uv.x, 1e-4);
    EXPECT_NEAR(back.y, uv.y, 1e-4);
}
