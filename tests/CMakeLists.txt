add_executable(gc_tests
    TokenizerTests.cpp
    ExpressionTests.cpp
    FormatterTests.cpp
    NumberFormatTests.cpp
    ViewportTests.cpp
    GridSpacingTests.cpp
    GraphTests.cpp
    ZoomTests.cpp
    LinearAlgebraTests.cpp
    BasisTests.cpp
    PlotTransformTests.cpp
    PlotDragTests.cpp
    ConcurrencyTests.cpp
    IntersectionTests.cpp
    SceneTests.cpp
    ParametersTests.cpp
    FrameTimerTests.cpp
    FrameSchedulerTests.cpp
    WindowSizingTests.cpp
    ThemeTransitionTests.cpp
    UiTests.cpp
    ${PROJECT_SOURCE_DIR}/src/app/ThemeTransition.cpp  # part of the app, not of a library
)
target_link_libraries(gc_tests PRIVATE gc_ui gc_platform GTest::gtest_main)  # gc_ui brings gc_plot and gc_math
gc_enable_warnings(gc_tests)

# Registers every TEST() as a separate CTest test.
include(GoogleTest)
gtest_discover_tests(gc_tests)
