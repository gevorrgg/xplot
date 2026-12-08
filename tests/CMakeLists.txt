add_executable(gc_tests
    TokenizerTests.cpp
    ExpressionTests.cpp
    FormatterTests.cpp
    ViewportTests.cpp
    GridSpacingTests.cpp
    GraphTests.cpp
    ZoomTests.cpp
    LinearAlgebraTests.cpp
    BasisTests.cpp
    PlotTransformTests.cpp
    ConcurrencyTests.cpp
    IntersectionTests.cpp
    SceneTests.cpp
)
target_link_libraries(gc_tests PRIVATE gc_plot GTest::gtest_main)
gc_enable_warnings(gc_tests)

# Registers every TEST() as a separate CTest test.
include(GoogleTest)
gtest_discover_tests(gc_tests)
