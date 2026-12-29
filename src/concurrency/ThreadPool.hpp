#pragma once

/// @file ThreadPool.hpp
/// @brief A fixed set of worker threads for data-parallel loops.

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

namespace gc::concurrency {

/// Runs data-parallel loops on a fixed set of worker threads.
///
/// parallel_for() is the only operation: it splits the indices among the
/// workers and the calling thread, and returns once every index has been
/// processed. Workers are started once and reused, so a loop costs a few
/// microseconds of scheduling, not thread creation.
///
/// A parallel_for() issued from inside a worker (a nested loop) runs on that
/// worker alone, so loops can never wait on each other and deadlock.
class ThreadPool {
public:
    /// Starts @p workers threads; 0 means "one fewer than the hardware
    /// threads" (the calling thread takes part in every loop).
    explicit ThreadPool(unsigned workers = 0);

    /// Finishes the queued work and joins the workers.
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    /// Threads taking part in a loop: the workers plus the caller.
    [[nodiscard]] unsigned concurrency() const { return static_cast<unsigned>(m_workers.size()) + 1; }

    /// Calls @p run_iteration(i) for every i in [0, @p iteration_count), in parallel and in no
    /// particular order, and returns when all calls have finished. If calls
    /// throw, the remaining indices are still processed and the first
    /// exception is rethrown here.
    void parallel_for(std::size_t iteration_count,
                      const std::function<void(std::size_t)>& run_iteration);

private:
    void worker_loop(std::stop_token stop);

    std::mutex m_mutex;
    std::condition_variable_any m_task_added;
    std::queue<std::function<void()>> m_tasks;
    std::vector<std::jthread> m_workers;  // last member: joined first
};

}  // namespace gc::concurrency
