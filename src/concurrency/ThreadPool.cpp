#include "concurrency/ThreadPool.hpp"

#include <algorithm>
#include <atomic>
#include <exception>
#include <latch>
#include <memory>

namespace gc::concurrency {
namespace {

/// Set on the pool's own threads, to run nested loops inline.
thread_local bool t_isWorker = false;

unsigned defaultWorkerCount() {
    const unsigned hardware = std::thread::hardware_concurrency();
    return hardware > 1 ? std::min(hardware - 1, 15u) : 1u;
}

/// The state shared by the threads running one parallelFor().
struct Loop {
    Loop(std::size_t indexCount, const std::function<void(std::size_t)>& loopBody, std::ptrdiff_t helpers)
        : count(indexCount), body(loopBody), finished(helpers) {}

    /// Takes indices until none are left.
    void run() {
        for (std::size_t i = next.fetch_add(1); i < count; i = next.fetch_add(1)) {
            try {
                body(i);
            } catch (...) {
                const std::scoped_lock lock(errorMutex);
                if (!error) error = std::current_exception();
            }
        }
    }

    const std::size_t count;
    const std::function<void(std::size_t)>& body;
    std::atomic<std::size_t> next{0};
    std::latch finished;  ///< counts the helper tasks down
    std::mutex errorMutex;
    std::exception_ptr error;
};

}  // namespace

ThreadPool::ThreadPool(unsigned workers) {
    if (workers == 0) workers = defaultWorkerCount();
    m_workers.reserve(workers);
    for (unsigned i = 0; i < workers; ++i) {
        m_workers.emplace_back([this](std::stop_token stop) { workerLoop(stop); });
    }
}

ThreadPool::~ThreadPool() {
    for (std::jthread& worker : m_workers) worker.request_stop();
    m_wake.notify_all();
    m_workers.clear();  // joins
}

void ThreadPool::workerLoop(std::stop_token stop) {
    t_isWorker = true;
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock lock(m_mutex);
            if (!m_wake.wait(lock, stop, [this] { return !m_tasks.empty(); })) return;  // stopping
            task = std::move(m_tasks.front());
            m_tasks.pop();
        }
        task();
    }
}

void ThreadPool::parallelFor(std::size_t count, const std::function<void(std::size_t)>& body) {
    if (count == 0) return;
    if (count == 1 || t_isWorker || m_workers.empty()) {
        for (std::size_t i = 0; i < count; ++i) body(i);
        return;
    }

    // Helpers on the workers, plus this thread; never more than there are
    // indices. The loop state lives on this stack frame: the latch makes
    // sure every helper is done with it before it goes away.
    const auto helpers = static_cast<std::ptrdiff_t>(std::min(count - 1, m_workers.size()));
    Loop loop(count, body, helpers);
    {
        const std::scoped_lock lock(m_mutex);
        for (std::ptrdiff_t h = 0; h < helpers; ++h) {
            m_tasks.emplace([&loop] {
                loop.run();
                loop.finished.count_down();
            });
        }
    }
    m_wake.notify_all();

    loop.run();
    loop.finished.wait();
    if (loop.error) std::rethrow_exception(loop.error);
}

}  // namespace gc::concurrency
