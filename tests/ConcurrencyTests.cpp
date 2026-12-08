#include "concurrency/ThreadPool.hpp"
#include "math/Expression.hpp"
#include "math/ExpressionPool.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <cmath>
#include <stdexcept>
#include <vector>

using gc::concurrency::ThreadPool;

TEST(ThreadPool, VisitsEveryIndexExactlyOnce) {
    ThreadPool pool(4);
    std::vector<std::atomic<int>> visits(10000);
    pool.parallelFor(visits.size(), [&](std::size_t i) { visits[i].fetch_add(1); });
    for (const auto& count : visits) EXPECT_EQ(count.load(), 1);
}

TEST(ThreadPool, HandlesEmptyAndSingleLoops) {
    ThreadPool pool(3);
    int calls = 0;
    pool.parallelFor(0, [&](std::size_t) { ++calls; });
    pool.parallelFor(1, [&](std::size_t) { ++calls; });
    EXPECT_EQ(calls, 1);
}

TEST(ThreadPool, NestedLoopsDoNotDeadlock) {
    ThreadPool pool(2);
    std::atomic<int> total = 0;
    pool.parallelFor(8, [&](std::size_t) {
        pool.parallelFor(100, [&](std::size_t) { total.fetch_add(1); });
    });
    EXPECT_EQ(total.load(), 800);
}

TEST(ThreadPool, RethrowsAfterFinishingTheOtherIndices) {
    ThreadPool pool(4);
    std::atomic<int> done = 0;
    EXPECT_THROW(pool.parallelFor(100,
                                  [&](std::size_t i) {
                                      if (i == 17) throw std::runtime_error("boom");
                                      done.fetch_add(1);
                                  }),
                 std::runtime_error);
    EXPECT_EQ(done.load(), 99);
}

TEST(ThreadPool, IsReusable) {
    ThreadPool pool;
    for (int round = 0; round < 50; ++round) {
        std::atomic<long> sum = 0;
        pool.parallelFor(1000, [&](std::size_t i) { sum.fetch_add(static_cast<long>(i)); });
        EXPECT_EQ(sum.load(), 999L * 1000L / 2L);
    }
}

TEST(Expression, CloneIsIndependent) {
    const auto f = gc::math::Expression::compile("y = 2x^2 + sin(x)").value();
    const auto copy = f.clone();
    for (const double x : {-2.0, 0.0, 0.5, 3.0}) EXPECT_DOUBLE_EQ(copy(x), f(x));
}

TEST(ExpressionPool, EvaluatesCorrectlyFromManyThreadsAtOnce) {
    const auto f = gc::math::Expression::compile("sqrt(x) * cos(x) + x^3").value();
    const gc::math::ExpressionPool pool(f);
    ThreadPool threads(6);

    std::vector<double> parallel(20000);
    threads.parallelFor(parallel.size() / 100, [&](std::size_t chunk) {
        const auto lease = pool.acquire();
        for (std::size_t n = chunk * 100; n < (chunk + 1) * 100; ++n) {
            parallel[n] = lease(static_cast<double>(n) * 0.001);
        }
    });
    for (std::size_t n = 0; n < parallel.size(); n += 97) {
        EXPECT_DOUBLE_EQ(parallel[n], f(static_cast<double>(n) * 0.001));
    }
}
