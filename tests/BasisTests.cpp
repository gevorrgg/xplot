#include "plot/view/AnimatedBasis.hpp"
#include "plot/view/Basis.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <optional>

using gc::plot::AnimatedBasis;
using gc::plot::Basis;
using gc::plot::BasisError;
using gc::plot::BasisVector;
using gc::plot::Vec2d;

namespace {

Basis make_basis(Vec2d i, Vec2d j) {
    const auto basis = Basis::make(i, j);
    EXPECT_TRUE(basis.has_value());
    return basis.value_or(Basis{});
}

void expect_vector_near(Vec2d actual, Vec2d expected, double tolerance = 1e-12) {
    EXPECT_NEAR(actual.x, expected.x, tolerance);
    EXPECT_NEAR(actual.y, expected.y, tolerance);
}

}  // namespace

TEST(Basis, StandardBasisLeavesCoordinatesUnchanged) {
    const Basis basis;
    EXPECT_TRUE(basis.is_standard());
    EXPECT_EQ(basis.to_standard({2.5, -3.0}), Vec2d(2.5, -3.0));
    EXPECT_EQ(basis.to_coordinates({2.5, -3.0}), Vec2d(2.5, -3.0));
    EXPECT_DOUBLE_EQ(basis.determinant(), 1.0);
}

TEST(Basis, CoordinatesAreTheCoefficientsOfTheBasisVectors) {
    const Basis basis = make_basis({2.0, 1.0}, {-1.0, 1.0});

    // (u, v) = (3, 2) is the point 3·î + 2·ĵ = (4, 5).
    expect_vector_near(basis.to_standard({3.0, 2.0}), {4.0, 5.0});
    expect_vector_near(basis.to_coordinates({4.0, 5.0}), {3.0, 2.0});
}

TEST(Basis, ToCoordinatesInvertsToStandard) {
    const Basis basis = make_basis({0.3, -1.7}, {2.2, 0.4});
    for (const Vec2d point :
         {Vec2d{0.0, 0.0}, Vec2d{1.0, 0.0}, Vec2d{-3.5, 8.25}, Vec2d{1e3, -2e2}}) {
        expect_vector_near(basis.to_coordinates(basis.to_standard(point)), point, 1e-9);
        expect_vector_near(basis.to_standard(basis.to_coordinates(point)), point, 1e-9);
    }
}

TEST(Basis, DeterminantIsTheSignedAreaOfTheUnitCell) {
    EXPECT_DOUBLE_EQ(make_basis({2.0, 0.0}, {0.0, 3.0}).determinant(), 6.0);
    EXPECT_DOUBLE_EQ(make_basis({1.0, 0.0}, {1.0, 1.0}).determinant(), 1.0);   // shear keeps area
    EXPECT_DOUBLE_EQ(make_basis({0.0, 1.0}, {1.0, 0.0}).determinant(), -1.0);  // mirrored
}

TEST(Basis, RejectsVectorsThatDoNotSpanThePlane) {
    EXPECT_EQ(Basis::make({1.0, 2.0}, {2.0, 4.0}).error(), BasisError::Parallel);
    EXPECT_EQ(Basis::make({1.0, 0.0}, {-3.0, 0.0}).error(), BasisError::Parallel);
    EXPECT_EQ(Basis::make({1.0, 0.0}, {1.0, 0.01}).error(), BasisError::Parallel);  // ≈ 0.57°
    EXPECT_EQ(Basis::make({0.0, 0.0}, {0.0, 1.0}).error(), BasisError::TooShort);
    EXPECT_EQ(Basis::make({1e5, 0.0}, {0.0, 1.0}).error(), BasisError::TooLong);
    EXPECT_EQ(Basis::make({NAN, 0.0}, {0.0, 1.0}).error(), BasisError::NotFinite);
    EXPECT_TRUE(Basis::make({1.0, 0.0}, {1.0, 0.05}).has_value());  // ≈ 2.9°: allowed
}

TEST(Basis, WithReplacesOneVector) {
    const auto changed = Basis{}.with_vector(BasisVector::J, {1.0, 1.0});
    ASSERT_TRUE(changed);
    EXPECT_EQ(changed->i(), Vec2d(1.0, 0.0));
    EXPECT_EQ(changed->j(), Vec2d(1.0, 1.0));
    EXPECT_FALSE(Basis{}.with_vector(BasisVector::J, {2.0, 0.0}));  // parallel to î
}

TEST(BasisInterpolation, StartsAndEndsExactly) {
    const Basis from = make_basis({1.0, 0.0}, {0.0, 1.0});
    const Basis to = make_basis({2.0, 1.0}, {-0.5, 1.5});
    EXPECT_EQ(Basis::interpolate(from, to, 0.0), from);
    EXPECT_EQ(Basis::interpolate(from, to, 1.0), to);
}

TEST(BasisInterpolation, RotatesInsteadOfCollapsing) {
    // Entry-wise blending of the rotations by +80° and −80° would pass
    // through a nearly singular matrix; the polar path stays a rotation.
    const Basis plus = make_basis({std::cos(1.4), std::sin(1.4)}, {-std::sin(1.4), std::cos(1.4)});
    const Basis minus =
        make_basis({std::cos(-1.4), std::sin(-1.4)}, {-std::sin(-1.4), std::cos(-1.4)});

    const auto middle = Basis::interpolate(plus, minus, 0.5);
    ASSERT_TRUE(middle);
    expect_vector_near(middle->i(), {1.0, 0.0}, 1e-12);
    expect_vector_near(middle->j(), {0.0, 1.0}, 1e-12);
}

TEST(BasisInterpolation, EveryIntermediateBasisKeepsTheOrientation) {
    const Basis from = make_basis({1.0, 0.0}, {0.0, 1.0});
    const Basis to = make_basis({-1.0, 0.2}, {0.4, -2.0});  // a half turn plus a stretch
    for (int step = 0; step <= 100; ++step) {
        const auto basis = Basis::interpolate(from, to, step / 100.0);
        ASSERT_TRUE(basis) << "t = " << step / 100.0;
        EXPECT_GT(basis->determinant(), 0.0);
    }
}

TEST(BasisInterpolation, WorksBetweenMirroredBases) {
    const Basis from = make_basis({0.0, 1.0}, {1.0, 0.0});
    const Basis to = make_basis({0.0, 2.0}, {1.0, 0.5});
    for (int step = 0; step <= 20; ++step) {
        const auto basis = Basis::interpolate(from, to, step / 20.0);
        ASSERT_TRUE(basis);
        EXPECT_LT(basis->determinant(), 0.0);
    }
}

TEST(BasisInterpolation, SwapTurnsThePlaneOverAboutTheDiagonal) {
    // Standard → swapped: a turn by πt about y = x, seen from above. Along
    // the diagonal nothing changes; across it lengths scale by cos πt.
    const Basis standard = make_basis({1.0, 0.0}, {0.0, 1.0});
    const Basis swapped = make_basis({0.0, 1.0}, {1.0, 0.0});
    for (const double progress : {0.1, 0.25, 0.4, 0.6, 0.75, 0.9}) {
        const auto basis = Basis::interpolate(standard, swapped, progress);
        ASSERT_TRUE(basis) << "t = " << progress;
        const double flip_cosine = std::cos(std::numbers::pi * progress);
        EXPECT_NEAR(basis->i().x, (1.0 + flip_cosine) / 2.0, 1e-12);
        EXPECT_NEAR(basis->i().y, (1.0 - flip_cosine) / 2.0, 1e-12);
        EXPECT_NEAR(basis->j().x, (1.0 - flip_cosine) / 2.0, 1e-12);
        EXPECT_NEAR(basis->j().y, (1.0 + flip_cosine) / 2.0, 1e-12);
    }
}

TEST(BasisInterpolation, MirrorImagesAreReachedThroughValidBases) {
    // det changes sign, so the path goes over the plane, never through a
    // degenerate basis: every step is valid, and it is continuous except
    // for a tiny step where the plane is edge-on.
    const Basis from = make_basis({1.0, 0.2}, {-0.3, 1.0});
    const Basis to = make_basis({2.0, 0.0}, {0.5, -1.0});
    std::optional<Basis> previous = from;
    for (int step = 1; step <= 400; ++step) {
        const double progress = step / 400.0;
        const auto basis = Basis::interpolate(from, to, progress);
        ASSERT_TRUE(basis) << "t = " << progress;
        EXPECT_EQ(basis->determinant() > 0.0, progress <= 0.5) << "t = " << progress;
        EXPECT_LT((basis->i() - previous->i()).length(), 0.1) << "t = " << progress;
        EXPECT_LT((basis->j() - previous->j()).length(), 0.1) << "t = " << progress;
        previous = basis;
    }
    EXPECT_EQ(*previous, to);
}

TEST(AnimatedBasis, MovesToTheTargetOverTime) {
    AnimatedBasis basis;
    const Basis target = make_basis({1.0, 0.0}, {1.0, 1.0});
    basis.animate_to(target);
    EXPECT_TRUE(basis.is_animating());
    EXPECT_EQ(basis.target(), target);

    basis.update(AnimatedBasis::duration_seconds / 2.0);
    EXPECT_NE(basis.current(), Basis{});
    EXPECT_NE(basis.current(), target);

    basis.update(AnimatedBasis::duration_seconds);
    EXPECT_FALSE(basis.is_animating());
    EXPECT_EQ(basis.current(), target);
}

TEST(AnimatedBasis, AnimatesToAMirrorImageToo) {
    AnimatedBasis basis;
    const Basis mirrored = make_basis({0.0, 1.0}, {1.0, 0.0});
    basis.animate_to(mirrored);
    EXPECT_TRUE(basis.is_animating());

    basis.update(AnimatedBasis::duration_seconds / 4.0);
    EXPECT_GT(basis.current().determinant(), 0.0);  // still turning, not yet over
    EXPECT_NE(basis.current(), Basis{});

    basis.update(AnimatedBasis::duration_seconds);
    EXPECT_EQ(basis.current(), mirrored);
}

TEST(AnimatedBasis, SetCancelsTheAnimation) {
    AnimatedBasis basis;
    basis.animate_to(make_basis({2.0, 0.0}, {0.0, 2.0}));
    basis.update(0.01);
    const Basis dragged = make_basis({1.0, 0.5}, {0.0, 1.0});
    basis.jump_to(dragged);
    EXPECT_FALSE(basis.is_animating());
    EXPECT_EQ(basis.current(), dragged);
}

TEST(AnimatedBasis, FollowGlidesExponentiallyAndOnlyMovesTheDraggedVector) {
    AnimatedBasis basis;
    const Basis target = Basis::make({3.0, 0.0}, {0.0, 1.0}).value();
    basis.follow(target);

    // After one time constant 1 − 1/e of the way is covered.
    basis.update(AnimatedBasis::follow_seconds);
    EXPECT_NEAR(basis.current().i().x, 1.0 + 2.0 * (1.0 - std::exp(-1.0)), 1e-12);
    EXPECT_EQ(basis.current().j(), (Vec2d{0.0, 1.0}));  // ĵ is not disturbed

    basis.update(1.0);
    EXPECT_EQ(basis.current(), target);
    EXPECT_FALSE(basis.is_animating());
}

TEST(AnimatedBasis, FollowIsIndependentOfTheFrameRate) {
    const Basis target = Basis::make({2.0, 1.0}, {0.0, 1.0}).value();
    AnimatedBasis one_step;
    AnimatedBasis ten_steps;
    one_step.follow(target);
    ten_steps.follow(target);
    one_step.update(0.02);
    for (int step = 0; step < 10; ++step) ten_steps.update(0.002);
    EXPECT_NEAR(one_step.current().i().x, ten_steps.current().i().x, 1e-12);
    EXPECT_NEAR(one_step.current().i().y, ten_steps.current().i().y, 1e-12);
}

TEST(AnimatedBasis, SetStopsFollowing) {
    AnimatedBasis basis;
    basis.follow(Basis::make({2.0, 0.0}, {0.0, 1.0}).value());
    const Basis fixed = Basis::make({1.0, 1.0}, {0.0, 1.0}).value();
    basis.jump_to(fixed);
    basis.update(0.1);
    EXPECT_EQ(basis.current(), fixed);
}

TEST(Basis, SwappedExchangesTheVectors) {
    const Basis swapped = Basis::standard().swapped();
    EXPECT_EQ(swapped, make_basis({0.0, 1.0}, {1.0, 0.0}));
    EXPECT_DOUBLE_EQ(swapped.determinant(), -1.0);  // the plane is turned over
}

TEST(Basis, SwappingTwiceGivesBackTheOriginal) {
    const Basis sheared = make_basis({1.0, 0.3}, {-0.5, 2.0});
    EXPECT_EQ(sheared.swapped().swapped(), sheared);
}

TEST(AnimatedBasis, SwappingTwiceMidAnimationEndsWhereItStarted) {
    AnimatedBasis basis;
    basis.animate_to(basis.target().swapped());
    basis.update(0.1);  // halfway through the page turn
    basis.animate_to(basis.target().swapped());
    for (int frame = 0; frame < 200; ++frame) basis.update(1.0 / 60.0);
    EXPECT_NEAR(basis.current().i().x, 1.0, 1e-9);
    EXPECT_NEAR(basis.current().i().y, 0.0, 1e-9);
    EXPECT_NEAR(basis.current().j().x, 0.0, 1e-9);
    EXPECT_NEAR(basis.current().j().y, 1.0, 1e-9);
}

TEST(Basis, RotatedTurnsBothVectorsCounterClockwise) {
    const Basis sheared = make_basis({1.0, 0.0}, {1.0, 1.0});
    const Basis turned = sheared.rotated(std::numbers::pi / 2.0);
    EXPECT_NEAR(turned.i().x, 0.0, 1e-12);
    EXPECT_NEAR(turned.i().y, 1.0, 1e-12);
    EXPECT_NEAR(turned.j().x, -1.0, 1e-12);
    EXPECT_NEAR(turned.j().y, 1.0, 1e-12);
    EXPECT_NEAR(turned.determinant(), sheared.determinant(), 1e-12);  // areas kept
}

TEST(AnimatedBasis, RotateByTurnsThroughTheWholeAngle) {
    // 270° counter-clockwise: halfway the turn is at 135°, not at −45° as
    // the short way to the same end position would be.
    AnimatedBasis basis;
    basis.rotate_by(1.5 * std::numbers::pi);
    EXPECT_TRUE(basis.is_animating());

    // Follow î frame by frame and add up how far it turns: always
    // forwards (counter-clockwise), 3π/2 in total.
    double previous = 0.0;
    double turned = 0.0;
    for (int step = 0; step < 10000 && basis.is_animating(); ++step) {
        basis.update(0.0005);
        const double now = std::atan2(basis.current().i().y, basis.current().i().x);
        const double delta = std::remainder(now - previous, 2.0 * std::numbers::pi);
        EXPECT_GE(delta, -1e-12);
        turned += delta;
        previous = now;
    }
    EXPECT_NEAR(turned, 1.5 * std::numbers::pi, 1e-9);
    EXPECT_FALSE(basis.is_animating());
    EXPECT_NEAR(basis.current().i().x, 0.0, 1e-12);
    EXPECT_NEAR(basis.current().i().y, -1.0, 1e-12);
}

TEST(AnimatedBasis, RotationsAddUp) {
    AnimatedBasis basis;
    basis.rotate_by(std::numbers::pi / 6.0);
    basis.rotate_by(std::numbers::pi / 3.0);  // starts from the first one's end
    basis.update(10.0);
    EXPECT_NEAR(basis.current().i().x, 0.0, 1e-12);
    EXPECT_NEAR(basis.current().i().y, 1.0, 1e-12);
}
