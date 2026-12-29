#include "plot/Picking.hpp"
#include "plot/Scene.hpp"
#include "plot/curves/CurveSampler.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <string>

using gc::plot::Basis;
using gc::plot::GraphList;
using gc::plot::PlotTransform;
using gc::plot::Scene;
using gc::plot::Vec2d;
using gc::plot::Viewport;

namespace {

class SceneTest : public testing::Test {
protected:
    SceneTest() { viewport.set_canvas({{0.0f, 0.0f}, {800.0f, 600.0f}}); }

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

    const auto* curve = scene.find_curve(graph.id());
    ASSERT_NE(curve, nullptr);
    ASSERT_EQ(curve->samples.size(), scene.grid().count);
    for (std::size_t sample_index = 0; sample_index < curve->samples.size(); ++sample_index) {
        const double expected = graph.evaluate(scene.grid().u(sample_index));
        if (std::isnan(expected)) {
            EXPECT_TRUE(std::isnan(curve->samples[sample_index]));
        } else {
            EXPECT_DOUBLE_EQ(curve->samples[sample_index], expected);
        }
    }
    EXPECT_EQ(curve->pieces, gc::plot::sample_curve(graph, transform));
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

    line.set_visible(false);
    scene.update(graphs, transform);
    EXPECT_TRUE(between(scene, true).empty());
    EXPECT_EQ(scene.find_curve(line.id()), nullptr);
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
    const sf::Vector2f expected = transform.to_screen(point.coordinates);
    EXPECT_FLOAT_EQ(point.screen.x, expected.x);
    EXPECT_FLOAT_EQ(point.screen.y, expected.y);
}

TEST_F(SceneTest, RecomputesOnlyWhatChanged) {
    graphs.add("sin(x)");
    graphs.add("cos(x)");
    auto& first = graphs[0];  // (add() may move earlier graphs)
    scene.update(graphs, transform);
    const auto* sine = scene.find_curve(first.id());
    const double* sine_data = sine->samples.data();

    // Nothing changed: the very same samples are kept.
    scene.update(graphs, transform);
    EXPECT_EQ(scene.find_curve(first.id())->samples.data(), sine_data);

    // A new formula for the first graph: its samples are redone.
    first.set_source("x");
    scene.update(graphs, transform);
    EXPECT_DOUBLE_EQ(scene.find_curve(first.id())->samples[10], scene.grid().u(10));

    // A new view: everything is redone, on the new grid.
    viewport.zoom_immediately({400.0f, 300.0f}, 2.0);
    scene.update(graphs, transform);
    EXPECT_EQ(scene.grid().count, gc::plot::make_sample_grid(transform).count);
    EXPECT_DOUBLE_EQ(scene.grid().step, gc::plot::make_sample_grid(transform).step);
}

TEST_F(SceneTest, IntersectionsCanBePicked) {
    graphs.add("x^2");
    graphs.add("x + 2");
    scene.update(graphs, transform);
    const sf::Vector2f on_screen = transform.to_screen({-1.0, 1.0});

    const auto picked =
        gc::plot::find_intersection_near(scene, on_screen + sf::Vector2f(3.0f, -2.0f), 10.0f);
    ASSERT_TRUE(picked.has_value());
    EXPECT_EQ(picked->kind, gc::plot::CurvePoint::Kind::Intersection);
    EXPECT_NEAR(picked->coordinates.x, -1.0, 1e-12);
    EXPECT_FALSE(
        gc::plot::find_intersection_near(scene, on_screen + sf::Vector2f(30.0f, 0.0f), 10.0f));
}

TEST_F(SceneTest, TracesParametricCurvesSmoothly) {
    const auto circle = graphs.add("(2cos(t), 2sin(t))").id();
    graphs.add("x");  // a function through the circle
    scene.update(graphs, transform);

    const auto* curve = scene.find_curve(circle);
    ASSERT_NE(curve, nullptr);
    ASSERT_EQ(curve->pieces.size(), 1u);
    const auto& piece = curve->pieces[0];
    for (std::size_t i = 0; i < piece.size(); ++i) {
        EXPECT_NEAR(viewport.to_world(piece[i]).length(), 2.0, 1e-3);
        if (i > 0) {
            EXPECT_LE((piece[i] - piece[i - 1]).length(), 3.01f);
        }
    }
    // Closed: it ends where it starts.
    EXPECT_LT((piece.front() - piece.back()).length(), 0.01f);
    EXPECT_EQ(between(scene, true).size(), 2u);
}

TEST_F(SceneTest, BreaksParametricCurvesAtJumps) {
    auto& curve = graphs.add("(t, tan(t))");
    curve.set_range({-3.0, 3.0});
    scene.update(graphs, transform);
    // tan jumps at ±π/2: three branches.
    EXPECT_EQ(scene.find_curve(curve.id())->pieces.size(), 3u);
}

TEST_F(SceneTest, PicksPointsOnParametricCurves) {
    graphs.add("(2cos(t), 2sin(t))");
    scene.update(graphs, transform);

    const sf::Vector2f top = transform.to_screen({0.0, 2.0});
    const auto picked =
        gc::plot::find_traced_point_near(graphs, scene, transform, top + sf::Vector2f(1.0f, -4.0f));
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
    std::ranges::sort(crossings, {}, [](const auto& crossing) { return crossing.coordinates.x; });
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
    graphs[0].set_color(sf::Color::Magenta);
    scene.update(graphs, transform);
    ASSERT_FALSE(between(scene, false).empty());
    EXPECT_EQ(between(scene, false)[0].ring, sf::Color::Magenta);
}

TEST_F(SceneTest, PointingPrefersMarkersThenTheClosestCurve) {
    graphs.add("x");
    graphs.add("(t, 1)");  // a horizontal segment from (0, 1) to (2π, 1)
    scene.update(graphs, transform);

    // On the axis crossing at the origin: the marker.
    const auto marker =
        gc::plot::find_point_near(graphs, scene, transform, transform.to_screen({0.0, 0.0}), 10.0f);
    ASSERT_TRUE(marker);
    EXPECT_EQ(marker->kind, gc::plot::CurvePoint::Kind::Intersection);

    // Near (1.5, 1): the curve is closer than y = x.
    const auto point = gc::plot::find_point_near(
        graphs, scene, transform, transform.to_screen({1.5, 1.0}) + sf::Vector2f(0.0f, 2.0f),
        10.0f);
    ASSERT_TRUE(point);
    EXPECT_EQ(point->graph, graphs[1].id());
    EXPECT_NEAR(point->coordinates.y, 1.0, 1e-3);
}

TEST_F(SceneTest, TracesImplicitCurvesAsClosedLoops) {
    const auto id = graphs.add("x^2 + y^2 = 4").id();
    scene.update(graphs, transform);

    const auto* curve = scene.find_curve(id);
    ASSERT_NE(curve, nullptr);
    ASSERT_EQ(curve->pieces.size(), 1u);
    const auto& loop = curve->pieces[0];
    EXPECT_GT(loop.size(), 50u);
    EXPECT_EQ(loop.front(), loop.back());  // closed
    for (const sf::Vector2f point : loop) EXPECT_NEAR(viewport.to_world(point).length(), 2.0, 2e-3);
}

TEST_F(SceneTest, ImplicitCurvesSkipPoles) {
    // x·y = 1 is a hyperbola; written as y = 1/x … as an equation in x and y
    // its left side minus right side, 1/x − y, changes sign across x = 0.
    const auto id = graphs.add("1/x - y = 0").id();
    scene.update(graphs, transform);
    const auto* curve = scene.find_curve(id);
    ASSERT_NE(curve, nullptr);
    EXPECT_EQ(curve->pieces.size(), 2u);  // the two branches, nothing along x = 0
    for (const auto& piece : curve->pieces) {
        for (const sf::Vector2f point : piece) {
            const Vec2d world = viewport.to_world(point);
            EXPECT_GT(std::abs(world.x), 0.1);
        }
    }
}

TEST_F(SceneTest, ImplicitCurvesFollowTheBasis) {
    basis = Basis::make({1.0, 0.5}, {-0.5, 1.0}).value();
    const auto id = graphs.add("x^2 + y^2 = 1").id();
    scene.update(graphs, transform);
    const auto* curve = scene.find_curve(id);
    ASSERT_NE(curve, nullptr);
    ASSERT_FALSE(curve->pieces.empty());
    const auto& loop = curve->pieces[0];
    for (const sf::Vector2f point : loop)
        EXPECT_NEAR(transform.to_coordinates(point).length(), 1.0, 3e-3);
}

TEST_F(SceneTest, ImplicitCurvesHaveNoSpikes) {
    // Circles of many radii in a skewed basis: some pass close to cell
    // corners, where two crossings nearly coincide. A step back between them
    // would draw a spike at the join.
    basis = Basis::make({1.0, 0.35}, {-0.45, 1.0}).value();
    for (int circle_index = 0; circle_index < 200; ++circle_index) {
        GraphList circles;
        circles.add("x^2 + y^2 = " + std::to_string(0.5 + 0.0137 * circle_index));
        Scene local{threads};
        local.update(circles, transform);
        for (const auto& loop : local.find_curve(circles[0].id())->pieces) {
            for (std::size_t i = 2; i < loop.size(); ++i) {
                ASSERT_GT((loop[i] - loop[i - 1]).dot(loop[i - 1] - loop[i - 2]), 0.0f)
                    << "circle " << circle_index;
            }
        }
    }
}

namespace {

/// By u, then by v where u is the same up to rounding.
bool in_order(Vec2d first, Vec2d second) {
    return std::abs(first.x - second.x) > 1e-6 ? first.x < second.x : first.y < second.y;
}

/// The scene's intersections between two graphs, sorted by u, then v.
std::vector<Vec2d> meeting_points(const Scene& scene) {
    std::vector<Vec2d> points;
    for (const auto& point : between(scene, true)) points.push_back(point.coordinates);
    std::ranges::sort(points, in_order);
    return points;
}

/// Expects @p points to be @p expected (both sorted by u, then v) to @p tolerance.
void expect_points(const std::vector<Vec2d>& points, const std::vector<Vec2d>& expected,
                   double tolerance = 1e-9) {
    ASSERT_EQ(points.size(), expected.size());
    for (std::size_t i = 0; i < points.size(); ++i) {
        EXPECT_NEAR(points[i].x, expected[i].x, tolerance) << "point " << i;
        EXPECT_NEAR(points[i].y, expected[i].y, tolerance) << "point " << i;
    }
}

}  // namespace

TEST_F(SceneTest, FindsWhereAnImplicitCurveMeetsAFunction) {
    graphs.add("x^2 + y^2 = 2");
    graphs.add("y = x^2");  // y² + y − 2 = 0: y = 1, x = ±1
    scene.update(graphs, transform);
    expect_points(meeting_points(scene), {{-1.0, 1.0}, {1.0, 1.0}});
}

TEST_F(SceneTest, FindsWhereTwoImplicitCurvesMeet) {
    graphs.add("x^2 + y^2 = 4");
    graphs.add("(x - 2)^2 + y^2 = 4");
    scene.update(graphs, transform);
    const double intersection_height = std::sqrt(3.0);
    expect_points(meeting_points(scene), {{1.0, -intersection_height}, {1.0, intersection_height}});
}

TEST_F(SceneTest, FindsWhereAParametricCurveMeetsOthers) {
    // The ellipse (3 cos t, sin t) and the circle of radius 2:
    // 9c² + (1 − c²) = 4, so cos t = ±√(3/8).
    graphs.add("(3cos(t), sin(t))");
    graphs.add("x^2 + y^2 = 4");
    scene.update(graphs, transform);
    const double x = 3.0 * std::sqrt(3.0 / 8.0);
    const double y = std::sqrt(5.0 / 8.0);
    expect_points(meeting_points(scene), {{-x, -y}, {-x, y}, {x, -y}, {x, y}});
}

TEST_F(SceneTest, FindsWhereTwoParametricCurvesMeet) {
    graphs.add("(2cos(t), 2sin(t))");
    auto& line = graphs.add("(t, t)");
    line.set_range({-3.0, 3.0});
    scene.update(graphs, transform);
    const double diagonal_coordinate = std::sqrt(2.0);
    expect_points(meeting_points(scene), {{-diagonal_coordinate, -diagonal_coordinate},
                                          {diagonal_coordinate, diagonal_coordinate}});
}

TEST_F(SceneTest, MarksWhereCurvesCrossTheAxes) {
    const auto circle = graphs.add("x^2 + y^2 = 4").id();
    graphs.add("(2cos(t) + 1, 2sin(t))");  // a closed loop: t = 0 and 2π are one point
    scene.update(graphs, transform);

    std::vector<Vec2d> of_circle;
    std::vector<Vec2d> of_loop;
    for (const auto& point : between(scene, false)) {
        (point.first == circle ? of_circle : of_loop).push_back(point.coordinates);
    }
    std::ranges::sort(of_circle, in_order);
    std::ranges::sort(of_loop, in_order);
    expect_points(of_circle, {{-2.0, 0.0}, {0.0, -2.0}, {0.0, 2.0}, {2.0, 0.0}});
    const double v = std::sqrt(3.0);
    expect_points(of_loop, {{-1.0, 0.0}, {0.0, -v}, {0.0, v}, {3.0, 0.0}});
}

TEST_F(SceneTest, CurveIntersectionsSkipPoles) {
    // 1/x − y changes sign across x = 0 without reaching zero there: the
    // hyperbola crosses neither axis, and y = −x does not meet it (x² = −1).
    graphs.add("1/x - y = 0");
    graphs.add("y = -x");
    scene.update(graphs, transform);
    EXPECT_TRUE(meeting_points(scene).empty());
    for (const auto& point : between(scene, false)) EXPECT_EQ(point.first, graphs[1].id());
}

TEST_F(SceneTest, CurveIntersectionsFollowTheBasis) {
    basis = Basis::make({1.0, 0.35}, {-0.45, 1.0}).value();
    graphs.add("x^2 + y^2 = 2");
    graphs.add("(t, t)").set_range({-3.0, 3.0});
    scene.update(graphs, transform);
    expect_points(meeting_points(scene), {{-1.0, -1.0}, {1.0, 1.0}});
}

TEST_F(SceneTest, SearchesOnlyForIntersectionsOfTheChangedGraph) {
    for (const char* source : {"sin(x)", "x/2", "x^2 + y^2 = 4", "(2cos(t), sin(t))"}) graphs.add(source);
    scene.update(graphs, transform);
    EXPECT_EQ(scene.search_count(), 6u + 4u);  // every pair, and every graph with the axes

    scene.update(graphs, transform);
    EXPECT_EQ(scene.search_count(), 0u);

    graphs[0].set_source("cos(x)");
    scene.update(graphs, transform);
    EXPECT_EQ(scene.search_count(), 3u + 1u);  // its three pairs and its axis crossings

    graphs[1].set_visible(false);  // nothing new to find
    scene.update(graphs, transform);
    EXPECT_EQ(scene.search_count(), 0u);
    graphs[1].set_visible(true);
    scene.update(graphs, transform);
    EXPECT_EQ(scene.search_count(), 3u + 1u);

    viewport.pan({10.0f, 0.0f});  // another view: everything
    scene.update(graphs, transform);
    EXPECT_EQ(scene.search_count(), 6u + 4u);
}

TEST_F(SceneTest, KeptIntersectionsEqualThoseFoundAnew) {
    for (const char* source : {"a*sin(x)", "x/2", "x^2 + y^2 = 4", "(2cos(t), a*sin(t))", "cos(x)"}) graphs.add(source);
    const auto set_a = [&](double parameter_value) {
        for (auto& graph : graphs)
            graph.set_parameters([parameter_value](const std::string&) { return parameter_value; });
    };
    const auto check = [&](const char* step) {
        SCOPED_TRACE(step);
        scene.update(graphs, transform);
        Scene fresh(threads);
        fresh.update(graphs, transform);
        ASSERT_EQ(scene.intersections().size(), fresh.intersections().size());
        EXPECT_FALSE(scene.intersections().empty());
        for (std::size_t i = 0; i < fresh.intersections().size(); ++i) {
            const auto& kept = scene.intersections()[i];
            const auto& found = fresh.intersections()[i];
            EXPECT_EQ(kept.coordinates, found.coordinates);
            EXPECT_EQ(kept.screen, found.screen);
            EXPECT_EQ(kept.first, found.first);
            EXPECT_EQ(kept.second, found.second);
            EXPECT_EQ(kept.ring, found.ring);
        }
    };
    set_a(1.0);
    check("start");
    set_a(1.5);
    check("a parameter moved");
    graphs[1].set_source("x/3 + 1");
    check("a formula edited");
    graphs[2].set_color(sf::Color::Red);
    graphs[0].set_source("sin(2x)");
    check("a color changed, another graph edited");
    graphs[4].set_visible(false);
    check("hidden");
    graphs[4].set_visible(true);
    check("shown again");
    graphs.remove_at(1);
    check("removed");
    graphs.add("x - 1");
    check("added");
    viewport.zoom_immediately({400.0f, 300.0f}, 1.3);
    check("zoomed");
}

namespace {

/// The longest step of the polylines along world y (@p axis 1) or x (@p axis 0).
double longest_step(const std::vector<gc::plot::ScreenPolyline>& pieces, const Viewport& viewport,
                    int axis) {
    double longest = 0.0;
    for (const auto& piece : pieces) {
        for (std::size_t i = 1; i < piece.size(); ++i) {
            const Vec2d step = viewport.to_world(piece[i]) - viewport.to_world(piece[i - 1]);
            longest = std::max(longest, std::abs(axis == 0 ? step.x : step.y));
        }
    }
    return longest;
}

}  // namespace

TEST_F(SceneTest, FunctionsBreakAtJumps) {
    // Each jumps by 1 (100 px): no line may join the steps.
    for (const char* source : {"floor(x)", "sign(x)", "round(x)", "ceil(x/2) + 0.3"}) {
        GraphList list;
        const auto id = list.add(source).id();
        Scene local{threads};
        local.update(list, transform);
        const auto* curve = local.find_curve(id);
        ASSERT_NE(curve, nullptr) << source;
        EXPECT_GT(curve->pieces.size(), 1u) << source;
        EXPECT_LT(longest_step(curve->pieces, viewport, 1), 0.05) << source;
        EXPECT_EQ(curve->pieces, gc::plot::sample_curve(list[0], transform)) << source;
    }
}

TEST_F(SceneTest, StepsReachUpToTheJump) {
    const auto id = graphs.add("floor(x)").id();
    scene.update(graphs, transform);
    // The step [0, 1) ends right before x = 1, not a pixel earlier.
    bool found = false;
    for (const auto& piece : scene.find_curve(id)->pieces) {
        const Vec2d first = viewport.to_world(piece.front());
        const Vec2d last = viewport.to_world(piece.back());
        if (std::abs(first.y) > 1e-3) continue;
        found = true;
        EXPECT_NEAR(first.x, 0.0, 1e-3);
        EXPECT_NEAR(last.x, 1.0, 1e-3);
    }
    EXPECT_TRUE(found);
}

TEST_F(SceneTest, SteepContinuousFunctionsStayConnected) {
    // As steep as a jump on screen, but continuous: one piece each.
    for (const char* source : {"atan(1000x)", "cbrt(x)", "50x"}) {
        GraphList list;
        const auto id = list.add(source).id();
        Scene local{threads};
        local.update(list, transform);
        EXPECT_EQ(local.find_curve(id)->pieces.size(), 1u) << source;
    }
}

TEST_F(SceneTest, ParametricCurvesBreakAtJumps) {
    // Jumps of 50 px: short next to the canvas, but jumps all the same.
    auto& curve = graphs.add("(floor(t)/2, t)");
    curve.set_range({-2.5, 2.5});
    scene.update(graphs, transform);
    const auto& pieces = scene.find_curve(curve.id())->pieces;
    EXPECT_EQ(pieces.size(), 6u);  // floor(t) = −3, −2, …, 2
    EXPECT_LT(longest_step(pieces, viewport, 0), 0.05);
}

TEST_F(SceneTest, ImplicitCurvesSkipJumps) {
    const auto id = graphs.add("floor(x) = y").id();
    scene.update(graphs, transform);
    const auto* curve = scene.find_curve(id);
    ASSERT_NE(curve, nullptr);
    ASSERT_FALSE(curve->pieces.empty());
    // Every point lies on a step: no lines join them at x = n.
    for (const auto& piece : curve->pieces) {
        for (const sf::Vector2f point : piece) {
            const Vec2d world = viewport.to_world(point);
            const double off_step = std::min(std::abs(world.y - std::floor(world.x - 0.05)),
                                             std::abs(world.y - std::floor(world.x + 0.05)));
            EXPECT_LT(off_step, 0.02) << world.x << ", " << world.y;
        }
    }
}

TEST_F(SceneTest, EquationsInXAloneAreSolved) {
    // sin(x) = 0.5 is the vertical lines x = π/6 + 2πk and 5π/6 + 2πk.
    const auto id = graphs.add("sin(x) = 0.5").id();
    scene.update(graphs, transform);
    const auto* curve = scene.find_curve(id);
    ASSERT_NE(curve, nullptr);
    ASSERT_FALSE(curve->pieces.empty());
    for (const auto& piece : curve->pieces) {
        for (const sf::Vector2f point : piece)
            EXPECT_NEAR(std::sin(viewport.to_world(point).x), 0.5, 1e-2);
    }
}

TEST_F(SceneTest, CurvesThatOnlyTouchZeroAreNotFound) {
    // Both sides meet without crossing: no sign change to find. The
    // function list says so (FunctionList), the curve is empty.
    for (const char* source : {"(x - y)^2 = 0", "x^2 + y^2 = 0"}) {
        GraphList list;
        const auto id = list.add(source).id();
        Scene local{threads};
        local.update(list, transform);
        const auto* curve = local.find_curve(id);
        ASSERT_NE(curve, nullptr) << source;
        EXPECT_TRUE(curve->pieces.empty()) << source;
    }
}

TEST_F(SceneTest, FrequentJumpsBreakAcrossTheWholeCanvas) {
    // A saw: a jump of 0.1 (10 px) every 2 px across a wide canvas. Each
    // jump costs evaluations, and all of them must fit, or the right part
    // of the plot gets lines again.
    viewport.set_canvas({{0.0f, 0.0f}, {1600.0f, 600.0f}});
    const auto id = graphs.add("floor(50x)/10 - 5x").id();
    scene.update(graphs, transform);
    const auto& pieces = scene.find_curve(id)->pieces;
    EXPECT_GT(pieces.size(), 790u);  // 16 units, 50 teeth each
    for (const auto& piece : pieces) {
        for (std::size_t i = 1; i < piece.size(); ++i) {
            // Along a tooth v only falls (down the screen); a line joining
            // two teeth would rise.
            ASSERT_GT(piece[i].y - piece[i - 1].y, -0.5f) << "at x = " << piece[i].x;
        }
    }
}

TEST_F(SceneTest, VerySteepContinuousFunctionsStayConnected) {
    // 314 px of rise within a hundredth of a pixel: still continuous.
    for (const char* source : {"atan(100000x)", "atan(10000x) + atan(10000(x - 1))"}) {
        GraphList list;
        const auto id = list.add(source).id();
        Scene local{threads};
        local.update(list, transform);
        EXPECT_EQ(local.find_curve(id)->pieces.size(), 1u) << source;
    }
}
