#include "math/NumberFormat.hpp"
#include "ui/PointText.hpp"

#include <gtest/gtest.h>

#include <limits>

TEST(NumberFormat, RoundsToTheDigitsAskedFor) {
    EXPECT_EQ(gc::math::format_number(-0.12345), "−0.1235");
    EXPECT_EQ(gc::math::format_number(2.0), "2");
    EXPECT_EQ(gc::math::format_number(100.0), "100");
    EXPECT_EQ(gc::math::format_number(0.99999), "1");
    EXPECT_EQ(gc::math::format_number(1.0000012, 8), "1.0000012");
    EXPECT_EQ(gc::math::format_number(1e-17), "0");
}

TEST(NumberFormat, WritesPowersOfTenAsSuperscripts) {
    EXPECT_EQ(gc::math::format_number(1.234e-5), "1.234·10⁻⁵");
    EXPECT_EQ(gc::math::format_number(-1e-5), "−10⁻⁵");
    EXPECT_EQ(gc::math::format_number(12345.0), "12345");
    EXPECT_EQ(gc::math::format_number(2.5e7), "2.5·10⁷");
    EXPECT_EQ(gc::math::format_scientific(9.9999e-6, 2), "10⁻⁵");
}

TEST(NumberFormat, LeavesWhatIsNoNumberReadable) {
    EXPECT_EQ(gc::math::format_number(-std::numeric_limits<double>::infinity()), "−inf");
    EXPECT_EQ(gc::math::format_number(std::numeric_limits<double>::quiet_NaN()), "nan");
}

TEST(PointText, NeighbouringPixelsReadDifferentlyWhenZoomedIn) {
    const auto here = gc::ui::describe_point({1.0, 0.5}, {1e-7, 1e-7});
    const auto next = gc::ui::describe_point({1.0000001, 0.4999999}, {1e-7, 1e-7});
    EXPECT_EQ(here.x, "1");
    EXPECT_EQ(next.x, "1.0000001");
    EXPECT_EQ(next.y, "0.4999999");
}

TEST(PointText, KeepsFourDigitsWhenZoomedOut) {
    const auto text = gc::ui::describe_point({0.12345, -3.14159}, {0.1, 0.1});
    EXPECT_EQ(text.x, "0.1235");
    EXPECT_EQ(text.y, "−3.142");
}
