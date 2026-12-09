#include "plot/CurveSampler.hpp"
#include "plot/Picking.hpp"
#include "plot/Scene.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

using gc::plot::Basis;
using gc::plot::GraphList;
using gc::plot::PlotTransform;
using gc::plot::Scene;
using gc::plot::Vec2d;
using gc::plot::Viewport;

namespace {

class SceneTest : public testing::Test {
protected:
    SceneTest() { viewport.setCanvas({{0.0f, 0.0f}, {800.0f, 600.0f}}); }

    gc::concurrency::ThreadPool threads{4};
    Viewport viewport;
    Basis basis;
    PlotTransform transform{viewport, basis};
    GraphList graphs;
    Scene scene{threads};
};

/// The scene's intersections between two functions, or with the axes.
std::vector<gc::plot::Intersection> between(const Scene& scene, bool functions) {
    std::vector<gc::plot::Intersection> result;
    for (const auto& point : scene.intersections()) {
        if (point.second.has_value() == functions) result.push_back(point);
    }
    return result;
}

}  // namespace

TEST_F(SceneTest, ParallelSamplesEqualSequentialOnes) {
    const auto& graph = graphs.add("tan(x) + sqrt(abs(x))");
    scene.update(graphs, transform);

    const auto* curve = scene.curve(graph.id());
    ASSERT_NE(curve, nullptr);
    ASSERT_EQ(curve->values.size(), scene.grid().count);
    for (std::size_t n = 0; n < curve->values.size(); ++n) {
        const double expected = graph.evaluate(scene.grid().u(n));
        if (std::isnan(expected)) {
            EXPECT_TRUE(std::isnan(curve->values[n]));
        } else {
            EXPECT_DOUBLE_EQ(curve->values[n], expected);
        }
    }
    EXPECT_EQ(curve->pieces, gc::plot::sampleCurve(graph, transform));
}

TEST_F(SceneTest, FindsIntersectionsOfVisibleGraphsOnly) {
    // The canvas shows x ∈ [−4, 4], y ∈ [−3, 3]: (−1, 1) is visible,
    // (2, 4) is not.
    graphs.add("x^2");
    auto& line = graphs.add("x + 2");  // the last one added: the reference stays valid
    scene.update(graphs, transform);
    const auto meetings = between(scene, true);
    ASSERT_EQ(meetings.size(), 1u);
    EXPECT_NEAR(meetings[0].coordinates.x, -1.0, 1e-12);
    EXPECT_NEAR(meetings[0].coordinates.y, 1.0, 1e-12);

    line.setVisible(false);
    scene.update(graphs, transform);
    EXPECT_TRUE(between(scene, true).empty());
    EXPECT_EQ(scene.curve(line.id()), nullptr);
}

TEST_F(SceneTest, IntersectionsFollowTheBasis) {
    graphs.add("x^2");
    graphs.add("x + 0.75");  // meet at (−0.5, 0.25) and (1.5, 2.25)
    basis = Basis::make({1.0, -0.5}, {0.0, 1.0}).value();
    scene.update(graphs, transform);
    const auto meetings = between(scene, true);
    ASSERT_EQ(meetings.size(), 2u);
    // Still the same coordinates in the basis; on screen they moved.
    const auto& point = meetings[1];
    EXPECT_NEAR(point.coordinates.x, 1.5, 1e-12);
    EXPECT_NEAR(point.coordinates.y, 2.25, 1e-12);
    const sf::Vector2f expected = transform.toScreen(point.coordinates);
    EXPECT_FLOAT_EQ(point.screen.x, expected.x);
    EXPECT_FLOAT_EQ(point.screen.y, expected.y);
}

TEST_F(SceneTest, RecomputesOnlyWhatChanged) {
    graphs.add("sin(x)");
    graphs.add("cos(x)");
    auto& first = graphs[0];  // (add() may move earlier graphs)
    scene.update(graphs, transform);
    const auto* sine = scene.curve(first.id());
    const double* sineData = sine->values.data();

    // Nothing changed: the very same samples are kept.
    scene.update(graphs, transform);
    EXPECT_EQ(scene.curve(first.id())->values.data(), sineData);

    // A new formula for the first graph: its samples are redone.
    first.setSource("x");
    scene.update(graphs, transform);
    EXPECT_DOUBLE_EQ(scene.curve(first.id())->values[10], scene.grid().u(10));

    // A new view: everything is redone, on the new grid.
    viewport.zoomImmediately({400.0f, 300.0f}, 2.0);
    scene.update(graphs, transform);
    EXPECT_EQ(scene.grid().count, gc::plot::sampleGrid(transform).count);
    EXPECT_DOUBLE_EQ(scene.grid().step, gc::plot::sampleGrid(transform).step);
}

TEST_F(SceneTest, IntersectionsCanBePicked) {
    graphs.add("x^2");
    graphs.add("x + 2");
    scene.update(graphs, transform);
    const sf::Vector2f onScreen = transform.toScreen({-1.0, 1.0});

    const auto picked = gc::plot::findIntersectionNear(scene, onScreen + sf::Vector2f(3.0f, -2.0f), 10.0f);
    ASSERT_TRUE(picked.has_value());
    EXPECT_EQ(picked->kind, gc::plot::CurvePoint::Kind::Intersection);
    EXPECT_NEAR(picked->coordinates.x, -1.0, 1e-12);
    EXPECT_FALSE(gc::plot::findIntersectionNear(scene, onScreen + sf::Vector2f(30.0f, 0.0f), 10.0f));
}

TEST_F(SceneTest, TracesParametricCurvesSmoothly) {
    const auto circle = graphs.add("(2cos(t), 2sin(t))").id();
    graphs.add("x");  // a function through the circle: no intersections with curves
    scene.update(graphs, transform);

    const auto* curve = scene.curve(circle);
    ASSERT_NE(curve, nullptr);
    ASSERT_EQ(curve->pieces.size(), 1u);
    const auto& piece = curve->pieces[0];
    for (std::size_t i = 0; i < piece.size(); ++i) {
        EXPECT_NEAR(viewport.toWorld(piece[i]).length(), 2.0, 1e-3);
        if (i > 0) {
            EXPECT_LE((piece[i] - piece[i - 1]).length(), 3.01f);
        }
    }
    // Closed: it ends where it starts.
    EXPECT_LT((piece.front() - piece.back()).length(), 0.01f);
    EXPECT_TRUE(between(scene, true).empty());
}

TEST_F(SceneTest, BreaksParametricCurvesAtJumps) {
    auto& curve = graphs.add("(t, tan(t))");
    curve.setRange({-3.0, 3.0});
    scene.update(graphs, transform);
    // tan jumps at ±π/2: three branches.
    EXPECT_EQ(scene.curve(curve.id())->pieces.size(), 3u);
}

TEST_F(SceneTest, PicksPointsOnParametricCurves) {
    graphs.add("(2cos(t), 2sin(t))");
    scene.update(graphs, transform);

    const sf::Vector2f top = transform.toScreen({0.0, 2.0});
    const auto picked = gc::plot::findTracedPointNear(graphs, scene, transform, top + sf::Vector2f(1.0f, -4.0f));
    ASSERT_TRUE(picked);
    EXPECT_NEAR(picked->coordinates.length(), 2.0, 0.02);
    EXPECT_NEAR(picked->coordinates.y, 2.0, 0.02);
}

TEST_F(SceneTest, MarksWhereFunctionsCrossTheAxes) {
    const auto id = graphs.add("x^2 - 1").id();
    scene.update(graphs, transform);

    // Zeros at ±1 and the value −1 at x = 0, in the function's color.
    auto crossings = between(scene, false);
    ASSERT_EQ(crossings.size(), 3u);
    std::ranges::sort(crossings, {}, [](const auto& p) { return p.coordinates.x; });
    EXPECT_NEAR(crossings[0].coordinates.x, -1.0, 1e-12);
    EXPECT_EQ(crossings[0].coordinates.y, 0.0);
    EXPECT_EQ(crossings[1].coordinates, (Vec2d{0.0, -1.0}));
    EXPECT_NEAR(crossings[2].coordinates.x, 1.0, 1e-12);
    EXPECT_EQ(crossings[0].first, id);
    EXPECT_EQ(crossings[0].ring, graphs[0].color());
}

TEST_F(SceneTest, MarksACrossingAtTheOriginOnce) {
    graphs.add("sin(x)");
    scene.update(graphs, transform);
    // Zeros at −π, 0 and π (the view shows x ∈ [−4, 4]); 0 is also the value at 0.
    EXPECT_EQ(between(scene, false).size(), 3u);
}

TEST_F(SceneTest, AxisMarkersFollowTheGraphsColor) {
    graphs.add("x");
    scene.update(graphs, transform);
    graphs[0].setColor(sf::Color::Magenta);
    scene.update(graphs, transform);
    ASSERT_FALSE(between(scene, false).empty());
    EXPECT_EQ(between(scene, false)[0].ring, sf::Color::Magenta);
}

TEST_F(SceneTest, PointingPrefersMarkersThenTheClosestCurve) {
    graphs.add("x");
    graphs.add("(t, 1)");  // a horizontal segment from (0, 1) to (2π, 1)
    scene.update(graphs, transform);

    // On the axis crossing at the origin: the marker.
    const auto marker = gc::plot::findPointNear(graphs, scene, transform, transform.toScreen({0.0, 0.0}), 10.0f);
    ASSERT_TRUE(marker);
    EXPECT_EQ(marker->kind, gc::plot::CurvePoint::Kind::Intersection);

    // Near (1.5, 1): the curve is closer than y = x.
    const auto point = gc::plot::findPointNear(graphs, scene, transform,
                                               transform.toScreen({1.5, 1.0}) + sf::Vector2f(0.0f, 2.0f), 10.0f);
    ASSERT_TRUE(point);
    EXPECT_EQ(point->graph, graphs[1].id());
    EXPECT_NEAR(point->coordinates.y, 1.0, 1e-3);
}

TEST_F(SceneTest, TracesImplicitCurvesAsClosedLoops) {
    const auto id = graphs.add("x^2 + y^2 = 4").id();
    scene.update(graphs, transform);

    const auto* curve = scene.curve(id);
    ASSERT_NE(curve, nullptr);
    ASSERT_EQ(curve->pieces.size(), 1u);
    const auto& loop = curve->pieces[0];
    EXPECT_GT(loop.size(), 50u);
    EXPECT_EQ(loop.front(), loop.back());  // closed
    for (const sf::Vector2f point : loop) EXPECT_NEAR(viewport.toWorld(point).length(), 2.0, 2e-3);
}

TEST_F(SceneTest, ImplicitCurvesSkipPoles) {
    // x·y = 1 is a hyperbola; written as y = 1/x … as an equation in x and y
    // its left side minus right side, 1/x − y, changes sign across x = 0.
    const auto id = graphs.add("1/x - y = 0").id();
    scene.update(graphs, transform);
    const auto* curve = scene.curve(id);
    ASSERT_NE(curve, nullptr);
    EXPECT_EQ(curve->pieces.size(), 2u);  // the two branches, nothing along x = 0
    for (const auto& piece : curve->pieces) {
        for (const sf::Vector2f point : piece) {
            const Vec2d world = viewport.toWorld(point);
            EXPECT_GT(std::abs(world.x), 0.1);
        }
    }
}

TEST_F(SceneTest, ImplicitCurvesFollowTheBasis) {
    basis = Basis::make({1.0, 0.5}, {-0.5, 1.0}).value();
    const auto id = graphs.add("x^2 + y^2 = 1").id();
    scene.update(graphs, transform);
    const auto* curve = scene.curve(id);
    ASSERT_NE(curve, nullptr);
    ASSERT_FALSE(curve->pieces.empty());
    for (const sf::Vector2f point : curve->pieces[0]) {
        EXPECT_NEAR(transform.toCoordinates(point).length(), 1.0, 3e-3);
    }
}
