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
    if (m_idle.empty()) {
        // Compiled under the lock: muparser setup then never runs on two
        // threads at once.
        return Lease(*this, std::make_unique<Expression>(m_prototype.clone()));
    }
    std::unique_ptr<Expression> expression = std::move(m_idle.back());
    m_idle.pop_back();
    return Lease(*this, std::move(expression));
}

void ExpressionPool::release(std::unique_ptr<Expression> expression) const {
    const std::scoped_lock lock(m_mutex);
    m_idle.push_back(std::move(expression));
}

}  // namespace gc::math
