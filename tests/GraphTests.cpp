#include "plot/Palette.hpp"
#include "plot/curves/CurveSampler.hpp"
#include "plot/graphs/GraphList.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <string>
#include <vector>

using gc::plot::Graph;
using gc::plot::GraphList;

TEST(Graph, ValidSourceCompilesAndEvaluates) {
    const Graph graph(1, "x^2", sf::Color::Red);
    EXPECT_TRUE(graph.is_plottable());
    EXPECT_TRUE(graph.error().empty());
    EXPECT_NEAR(graph.evaluate(3.0), 9.0, 1e-9);
}

TEST(Graph, InvalidSourceReportsErrorAndIsNotPlotted) {
    const Graph graph(1, "x +", sf::Color::Red);
    EXPECT_FALSE(graph.is_plottable());
    EXPECT_FALSE(graph.error().empty());
    EXPECT_TRUE(std::isnan(graph.evaluate(1.0)));
}

TEST(Graph, BlankSourceIsNeitherPlottedNorAnError) {
    const Graph graph(1, "   ", sf::Color::Red);
    EXPECT_TRUE(graph.is_blank());
    EXPECT_FALSE(graph.is_plottable());
    EXPECT_TRUE(graph.error().empty());
}

TEST(Graph, EditingSourceRecompiles) {
    Graph graph(1, "x +", sf::Color::Red);
    graph.set_source("x + 1");
    EXPECT_TRUE(graph.is_plottable());
    EXPECT_NEAR(graph.evaluate(1.0), 2.0, 1e-9);
}

TEST(Graph, HiddenGraphIsNotPlotted) {
    Graph graph(1, "x", sf::Color::Red);
    graph.set_visible(false);
    EXPECT_FALSE(graph.is_plottable());
}

TEST(GraphList, AssignsUniqueIdsAndNextPaletteColor) {
    GraphList graphs;
    const auto first_id = graphs.add("x").id();
    const auto second_id = graphs.add("2x").id();
    EXPECT_NE(first_id, second_id);
    EXPECT_EQ(graphs[0].color(), gc::plot::graph_colors[0]);
    EXPECT_EQ(graphs[1].color(), gc::plot::graph_colors[1]);

    graphs.remove_at(0);
    ASSERT_EQ(graphs.size(), 1u);
    EXPECT_EQ(graphs[0].id(), second_id);
}

TEST(CurveSampler, SplitsCurvesAtAsymptotesAndWhereUndefined) {
    gc::plot::Viewport viewport;
    viewport.set_canvas({{0.0f, 0.0f}, {800.0f, 600.0f}});  // x in [-4, 4]
    const gc::plot::Basis basis;
    const gc::plot::PlotTransform transform(viewport, basis);

    const Graph tangent(1, "tan(x)", sf::Color::Red);
    EXPECT_EQ(gc::plot::sample_curve(tangent, transform).size(), 3u);  // breaks at ±π/2

    const Graph root(2, "sqrt(x)", sf::Color::Red);
    EXPECT_EQ(gc::plot::sample_curve(root, transform).size(), 1u);

    const Graph line(3, "x", sf::Color::Red);
    EXPECT_EQ(gc::plot::sample_curve(line, transform).size(), 1u);
}

TEST(Graph, PairOfFunctionsOfTIsAParametricCurve) {
    const Graph graph(1, "(cos(t), sin(t))", sf::Color::Red);
    ASSERT_TRUE(graph.is_plottable()) << graph.error();
    EXPECT_TRUE(graph.is_parametric());
    const gc::plot::Vec2d point = graph.evaluate_point(std::numbers::pi / 2.0);
    EXPECT_NEAR(point.x, 0.0, 1e-9);
    EXPECT_NEAR(point.y, 1.0, 1e-9);
    EXPECT_TRUE(std::isnan(graph.evaluate(0.0)));  // not a function of x
}

TEST(Graph, ErrorInEitherPartOfACurveIsReported) {
    const Graph graph(1, "(cos(t), sin(t)", sf::Color::Red);
    EXPECT_FALSE(graph.is_plottable());
    EXPECT_FALSE(graph.error().empty());
}

TEST(Graph, ParametersAreCollectedFromEveryPart) {
    Graph graph(1, "(a cos(t), b sin(t) + a)", sf::Color::Red);
    EXPECT_EQ(graph.parameters(), (std::vector<std::string>{"a", "b"}));

    const auto revision = graph.revision();
    graph.set_parameters([](const std::string& name) { return name == "a" ? 2.0 : 3.0; });
    EXPECT_NE(graph.revision(), revision);
    EXPECT_NEAR(graph.evaluate_point(0.0).x, 2.0, 1e-9);
    EXPECT_NEAR(graph.evaluate_point(0.0).y, 2.0, 1e-9);

    // The same values again change nothing, so cached samples stay valid.
    const auto unchanged = graph.revision();
    graph.set_parameters([](const std::string& name) { return name == "a" ? 2.0 : 3.0; });
    EXPECT_EQ(graph.revision(), unchanged);
}

TEST(Graph, ChangingTheRangeOfTChangesTheRevision) {
    Graph graph(1, "(t, t)", sf::Color::Red);
    const auto revision = graph.revision();
    graph.set_range({-1.0, 1.0});
    EXPECT_NE(graph.revision(), revision);
    EXPECT_EQ(graph.range().min, -1.0);
}

TEST(Graph, EquationInXAndYIsAnImplicitCurve) {
    const Graph circle(1, "x^2 + y^2 = 1", sf::Color::Red);
    ASSERT_TRUE(circle.is_plottable()) << circle.error();
    EXPECT_EQ(circle.kind(), Graph::Kind::Implicit);
    EXPECT_EQ(circle.pretty_text(), "\U0001D465² + \U0001D466² = 1");

    const auto evaluate_equation = circle.expression_pool()->acquire();
    EXPECT_NEAR(evaluate_equation(0.6, 0.8), 0.0, 1e-12);  // left side minus right side

    EXPECT_EQ(Graph(2, "x = 3", sf::Color::Red).kind(), Graph::Kind::Implicit);
    EXPECT_EQ(Graph(3, "y^2 = x", sf::Color::Red).kind(), Graph::Kind::Implicit);
}

TEST(Graph, YEqualsAFunctionOfXStaysAFunction) {
    EXPECT_EQ(Graph(1, "y = x^2", sf::Color::Red).kind(), Graph::Kind::Function);
    EXPECT_EQ(Graph(2, "f(x) = x^2", sf::Color::Red).kind(), Graph::Kind::Function);
    EXPECT_EQ(Graph(3, "y = x + y/2", sf::Color::Red).kind(), Graph::Kind::Implicit);
}

TEST(Graph, EquationNeedsBothSides) {
    const Graph graph(1, "x^2 + y^2 =", sf::Color::Red);
    EXPECT_FALSE(graph.is_plottable());
    EXPECT_FALSE(graph.error().empty());
}

TEST(Palette, DarkBackgroundLiftsDarkColors) {
    // The light theme draws colors as they are.
    for (const sf::Color color : gc::plot::graph_colors)
        EXPECT_EQ(gc::plot::adapt_to_background(color, false), color);

    // Graphite becomes a light, slightly cool grey, as it was dark and slightly cool.
    const sf::Color graphite = gc::plot::adapt_to_background(gc::plot::graph_colors[7], true);
    EXPECT_GT(graphite.r, 140);
    EXPECT_NEAR(graphite.r, graphite.g, 6);
    EXPECT_NEAR(graphite.g, graphite.b, 20);

    // Blue stays blue — the same hue, lighter — and keeps its alpha.
    const sf::Color blue = gc::plot::adapt_to_background(sf::Color(45, 112, 179, 128), true);
    EXPECT_GT(blue.b, blue.g);
    EXPECT_GT(blue.g, blue.r);
    EXPECT_GT(blue.r + blue.g + blue.b, 45 + 112 + 179);
    EXPECT_EQ(blue.a, 128);

    // Colors light enough already are left alone.
    EXPECT_EQ(gc::plot::adapt_to_background(sf::Color(250, 200, 120), true),
              sf::Color(250, 200, 120));
}

TEST(Graph, EquationsWithABuiltInFunctionOnTheLeftAreNotDefinitions) {
    // f(x) = … defines a function, but sin(x) = … is an equation in x.
    for (const char* source : {"sin(x) = 0.5", "ln(x) = 1", "abs(x) = 0", "x(x) = 2", "pi(x) = 1"}) {
        EXPECT_EQ(Graph(1, source, sf::Color::Red).kind(), Graph::Kind::Implicit) << source;
    }
    EXPECT_EQ(Graph(2, "g(x) = 0.5", sf::Color::Red).kind(), Graph::Kind::Function);
    EXPECT_EQ(Graph(3, "y(x) = x^2", sf::Color::Red).kind(), Graph::Kind::Function);
}

TEST(Graph, ErrorMessagesNameTheActualProblem) {
    EXPECT_EQ(Graph(1, "x!", sf::Color::Red).error(), "Factorial '!' is not supported");
    EXPECT_EQ(Graph(2, "x^2+y^2=1=2", sf::Color::Red).error(), "Only one '=' is allowed");
    EXPECT_EQ(Graph(3, "sinx + 1", sf::Color::Red).error(), "Unknown name 'sinx'");
    EXPECT_EQ(Graph(4, "x $ 2", sf::Color::Red).error(), "Unexpected symbol '$'");
    // Comparisons are no second '='.
    EXPECT_TRUE(Graph(5, "y = (x <= 1)", sf::Color::Red).error().empty());
}

TEST(Graph, AVariableWithAnIndexIsPointedOut) {
    const Graph product(1, "2x3", sf::Color::Red);
    EXPECT_TRUE(product.is_plottable());
    EXPECT_EQ(product.parameters(), std::vector<std::string>{"x3"});
    EXPECT_NE(product.notice().find("x3"), std::string::npos);

    EXPECT_TRUE(Graph(2, "a1 x + k_2", sf::Color::Red).notice().empty());
    EXPECT_TRUE(Graph(3, "x^3", sf::Color::Red).notice().empty());
    EXPECT_FALSE(Graph(4, "(t1, t)", sf::Color::Red).notice().empty());
}
