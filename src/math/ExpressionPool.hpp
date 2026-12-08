#pragma once

/// @file ExpressionPool.hpp
/// @brief Copies of one Expression for evaluating it on several threads.

#include "math/Expression.hpp"

#include <memory>
#include <mutex>
#include <vector>

namespace gc::math {

/// Thread-safe access to one function from many threads.
///
/// muparser keeps the variable and its evaluation stack inside the parser,
/// so one Expression must not be evaluated by two threads at once. The pool
/// hands each thread its own copy for as long as it holds a Lease, creating
/// copies on demand and reusing them afterwards.
class ExpressionPool {
public:
    /// Exclusive use of one copy; returns it to the pool when destroyed.
    class Lease {
    public:
        Lease(Lease&& other) noexcept;
        Lease& operator=(Lease&&) = delete;
        Lease(const Lease&) = delete;
        Lease& operator=(const Lease&) = delete;
        ~Lease();

        /// Evaluates the function at @p x (NaN where undefined).
        [[nodiscard]] double operator()(double x) const { return (*m_expression)(x); }

    private:
        friend class ExpressionPool;
        Lease(const ExpressionPool& pool, std::unique_ptr<Expression> expression);

        const ExpressionPool* m_pool;
        std::unique_ptr<Expression> m_expression;
    };

    explicit ExpressionPool(const Expression& prototype) : m_prototype(prototype.clone()) {}

    /// A copy no other thread is using. Safe to call from any thread.
    [[nodiscard]] Lease acquire() const;

private:
    void release(std::unique_ptr<Expression> expression) const;

    mutable std::mutex m_mutex;
    Expression m_prototype;  ///< only cloned, under the mutex
    mutable std::vector<std::unique_ptr<Expression>> m_idle;
};

}  // namespace gc::math
