#pragma once

/// @file ExpressionPool.hpp
/// @brief Copies of one Expression for evaluating it on several threads.

#include "math/Expression.hpp"

#include <memory>
#include <mutex>
#include <span>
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
        /// Takes over the copy; @p other returns nothing to the pool.
        Lease(Lease&& other) noexcept;
        Lease& operator=(Lease&&) = delete;
        Lease(const Lease&) = delete;
        Lease& operator=(const Lease&) = delete;
        ~Lease();

        /// Evaluates the function at @p x (NaN where undefined).
        [[nodiscard]] double operator()(double x) const { return (*m_expression)(x); }
        /// Evaluates a function of x and y at (@p x, @p y).
        [[nodiscard]] double operator()(double x, double y) const { return (*m_expression)(x, y); }

    private:
        friend class ExpressionPool;
        Lease(const ExpressionPool& pool, std::unique_ptr<Expression> expression);

        const ExpressionPool* m_pool;
        std::unique_ptr<Expression> m_expression;
    };

    /// A pool of copies of @p prototype, with its current parameter values.
    explicit ExpressionPool(const Expression& prototype) : m_prototype(prototype.clone()) {
        for (std::size_t i = 0; i < m_prototype.parameters().size(); ++i) {
            m_parameters.push_back(m_prototype.parameter(i));
        }
    }

    /// A copy no other thread is using, with the latest parameter values.
    /// Safe to call from any thread.
    [[nodiscard]] Lease acquire() const;

    /// Sets the parameter values (in the order of Expression::parameters())
    /// that copies acquired from now on use.
    void set_parameters(std::span<const double> parameter_values);

private:
    void release(std::unique_ptr<Expression> expression) const;

    mutable std::mutex m_mutex;
    std::vector<double> m_parameters;
    Expression m_prototype;  ///< only cloned, under the mutex
    mutable std::vector<std::unique_ptr<Expression>> m_free_expressions;
};

}  // namespace gc::math
