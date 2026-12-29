#include "concurrency/ThreadPool.hpp"

#include <algorithm>
#include <atomic>
#include <exception>
#include <latch>
#include <memory>

namespace gc::concurrency {
namespace {

/// Set on the pool's own threads, to run nested loops inline.
thread_local bool t_is_worker_thread = false;

/// The state shared by the threads running one parallel_for().
struct ParallelLoop {
    ParallelLoop(std::size_t index_count, const std::function<void(std::size_t)>& loop_body,
                 std::ptrdiff_t helper_count)
        : iteration_count(index_count), run_iteration(loop_body), finished_helpers(helper_count) {}

    /// Takes indices until none are left.
    void run_iterations() {
        for (std::size_t i = next_index.fetch_add(1); i < iteration_count;
             i = next_index.fetch_add(1)) {
            try {
                run_iteration(i);
            } catch (...) {
                const std::scoped_lock lock(error_mutex);
                if (!first_error) first_error = std::current_exception();
            }
        }
    }

    const std::size_t iteration_count;
    const std::function<void(std::size_t)>& run_iteration;
    std::atomic<std::size_t> next_index{0};
    std::latch finished_helpers;  ///< counts the helper tasks down
    std::mutex error_mutex;
    std::exception_ptr first_error;
};

unsigned choose_worker_count();

}  // namespace

ThreadPool::ThreadPool(unsigned workers) {
    if (workers == 0) workers = choose_worker_count();
    m_workers.reserve(workers);
    for (unsigned i = 0; i < workers; ++i) {
        m_workers.emplace_back([this](std::stop_token stop) { worker_loop(stop); });
    }
}

ThreadPool::~ThreadPool() {
    for (std::jthread& worker : m_workers) worker.request_stop();
    m_task_added.notify_all();
    m_workers.clear();  // joins
}

void ThreadPool::parallel_for(std::size_t iteration_count,
                              const std::function<void(std::size_t)>& run_iteration) {
    if (iteration_count == 0) return;
    if (iteration_count == 1 || t_is_worker_thread || m_workers.empty()) {
        for (std::size_t i = 0; i < iteration_count; ++i) run_iteration(i);
        return;
    }

    // Helpers on the workers, plus this thread; never more than there are
    // indices. The loop state lives on this stack frame: the latch makes
    // sure every helper is done with it before it goes away.
    const auto helper_count =
        static_cast<std::ptrdiff_t>(std::min(iteration_count - 1, m_workers.size()));
    ParallelLoop loop(iteration_count, run_iteration, helper_count);
    {
        const std::scoped_lock lock(m_mutex);
        for (std::ptrdiff_t helper = 0; helper < helper_count; ++helper) {
            m_tasks.emplace([&loop] {
                loop.run_iterations();
                loop.finished_helpers.count_down();
            });
        }
    }
    m_task_added.notify_all();

    loop.run_iterations();
    loop.finished_helpers.wait();
    if (loop.first_error) std::rethrow_exception(loop.first_error);
}

void ThreadPool::worker_loop(std::stop_token stop) {
    t_is_worker_thread = true;
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock lock(m_mutex);
            if (!m_task_added.wait(lock, stop, [this] { return !m_tasks.empty(); }))
                return;  // stopping
            task = std::move(m_tasks.front());
            m_tasks.pop();
        }
        task();
    }
}

namespace {

unsigned choose_worker_count() {
    const unsigned hardware_threads = std::thread::hardware_concurrency();
    return hardware_threads > 1 ? std::min(hardware_threads - 1, 15u) : 1u;
}

}  // namespace
}  // namespace gc::concurrency
