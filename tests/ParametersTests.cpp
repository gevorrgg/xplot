#include "plot/graphs/Parameters.hpp"

#include <gtest/gtest.h>

using gc::plot::GraphList;
using gc::plot::Parameters;

TEST(Parameters, AppearInOrderOfFirstUseAndReachTheGraphs) {
    GraphList graphs;
    graphs.add("b x + a");
    graphs.add("a x^2 + c");
    Parameters parameters;
    parameters.sync_with_graphs(graphs);

    ASSERT_EQ(parameters.used().size(), 3u);
    EXPECT_EQ(parameters.used()[0].name, "b");
    EXPECT_EQ(parameters.used()[1].name, "a");
    EXPECT_EQ(parameters.used()[2].name, "c");

    parameters.find("a")->value = 5.0;
    parameters.sync_with_graphs(graphs);
    EXPECT_NEAR(graphs[0].evaluate(0.0), 5.0, 1e-9);
    EXPECT_NEAR(graphs[1].evaluate(1.0), 6.0, 1e-9);
}

TEST(Parameters, AreHiddenWhenUnusedButKeepTheirValues) {
    GraphList graphs;
    graphs.add("k x");
    Parameters parameters;
    parameters.sync_with_graphs(graphs);
    parameters.used()[0].value = 4.0;

    graphs[0].set_source("x");
    parameters.sync_with_graphs(graphs);
    EXPECT_TRUE(parameters.used().empty());

    graphs[0].set_source("k x");
    parameters.sync_with_graphs(graphs);
    ASSERT_EQ(parameters.used().size(), 1u);
    EXPECT_EQ(parameters.used()[0].value, 4.0);
    EXPECT_NEAR(graphs[0].evaluate(2.0), 8.0, 1e-9);
}

TEST(Parameters, PlayingSweepsAndTurnsBackAtTheEnds) {
    GraphList graphs;
    graphs.add("a");
    Parameters parameters;
    parameters.sync_with_graphs(graphs);
    auto& parameter = parameters.used()[0];
    parameter.min = 0.0;
    parameter.max = 1.0;
    parameter.value = 0.5;
    parameter.is_playing = true;
    EXPECT_TRUE(parameters.is_animating());

    // A quarter of a sweep up: from 0.5 to 0.75.
    parameters.animate(Parameters::sweep_seconds / 4.0);
    EXPECT_NEAR(parameter.value, 0.75, 1e-9);

    // Half a sweep more: up to 1, then back down to 0.75.
    parameters.animate(Parameters::sweep_seconds / 2.0);
    EXPECT_NEAR(parameter.value, 0.75, 1e-9);
    EXPECT_EQ(parameter.direction, -1);

    parameter.is_playing = false;
    parameters.animate(1.0);
    EXPECT_NEAR(parameter.value, 0.75, 1e-9);
}

TEST(Parameters, StepSnapsToWholeStepsInsideTheRange) {
    gc::plot::Parameter parameter{.name = "a", .min = 0.0, .max = 1.0, .step = 0.3};
    EXPECT_NEAR(parameter.snap_to_step(0.4), 0.3, 1e-12);
    EXPECT_NEAR(parameter.snap_to_step(0.5), 0.6, 1e-12);
    EXPECT_NEAR(parameter.snap_to_step(0.99), 0.9, 1e-12);  // 1.2 would leave the range
    EXPECT_EQ(parameter.snap_to_step(-5.0), 0.0);
    parameter.step = 0.0;
    EXPECT_EQ(parameter.snap_to_step(0.42), 0.42);
}

TEST(Parameters, PlayingWithAStepMovesStepByStep) {
    GraphList graphs;
    graphs.add("a");
    Parameters parameters;
    parameters.sync_with_graphs(graphs);
    auto& parameter = parameters.used()[0];
    parameter.min = 0.0;
    parameter.max = 10.0;
    parameter.step = 1.0;
    parameter.value = 0.0;
    parameter.is_playing = true;

    // Many short frames, each less than a step: the value still advances.
    const double frame = Parameters::sweep_seconds / 10.0 / 4.0;  // a quarter step
    for (int i = 0; i < 6; ++i) parameters.animate(frame);
    EXPECT_EQ(parameter.value, 2.0);  // 1.5 steps → nearest whole step
    for (int i = 0; i < 6; ++i) parameters.animate(frame);
    EXPECT_EQ(parameter.value, 3.0);
}
