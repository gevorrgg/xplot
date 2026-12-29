#include "math/ExpressionPool.hpp"

namespace gc::math {

ExpressionPool::Lease::Lease(const ExpressionPool& pool, std::unique_ptr<Expression> expression)
    : m_pool(&pool), m_expression(std::move(expression)) {}

ExpressionPool::Lease::Lease(Lease&& other) noexcept
    : m_pool(other.m_pool), m_expression(std::move(other.m_expression)) {}

ExpressionPool::Lease::~Lease() {
    if (m_expression) m_pool->release(std::move(m_expression));
}

ExpressionPool::Lease ExpressionPool::acquire() const {
    const std::scoped_lock lock(m_mutex);
    std::unique_ptr<Expression> expression;
    if (m_free_expressions.empty()) {
        // Compiled under the lock: muparser setup then never runs on two
        // threads at once.
        expression = std::make_unique<Expression>(m_prototype.clone());
    } else {
        expression = std::move(m_free_expressions.back());
        m_free_expressions.pop_back();
    }
    for (std::size_t i = 0; i < m_parameters.size(); ++i)
        expression->set_parameter(i, m_parameters[i]);
    return Lease(*this, std::move(expression));
}

void ExpressionPool::set_parameters(std::span<const double> parameter_values) {
    const std::scoped_lock lock(m_mutex);
    m_parameters.assign(parameter_values.begin(), parameter_values.end());
}

void ExpressionPool::release(std::unique_ptr<Expression> expression) const {
    const std::scoped_lock lock(m_mutex);
    m_free_expressions.push_back(std::move(expression));
}

}  // namespace gc::math
