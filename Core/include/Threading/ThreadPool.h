/**
 * @file ThreadPool.h
 * @brief Fixed-size worker thread pool supporting future-returning and detached background tasks.
 */
#pragma once

#include <vector>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <future>
#include <functional>
#include <atomic>
#include <memory>
#include <type_traits>
#include <stdexcept>

/**
 * @class ThreadPool
 * @ingroup Core
 * @brief Thread-safe FIFO worker pool for offloading I/O and CPU-bound tasks from the main loop.
 */
class ThreadPool
{
public:
    /**
     * @brief Constructs and launches the worker threads.
     * @param threadCount Number of worker threads to spawn (`0` auto-detects based on hardware concurrency).
     */
    explicit ThreadPool(size_t threadCount = 0);

    /// @brief Stops and joins all worker threads cleanly.
    ~ThreadPool();

    /// @brief Non-copyable.
    ThreadPool(const ThreadPool&) = delete;
    /// @brief Non-copy-assignable.
    ThreadPool& operator=(const ThreadPool&) = delete;
    /// @brief Non-movable.
    ThreadPool(ThreadPool&&) = delete;
    /// @brief Non-move-assignable.
    ThreadPool& operator=(ThreadPool&&) = delete;

    /**
     * @brief Enqueues a callable task and returns a `std::future` for its return value.
     * @tparam F Callable type.
     * @tparam Args Argument types forwarded to @p f.
     * @param f Callable object to execute on a worker thread.
     * @param args Arguments forwarded to @p f.
     * @return Future holding the result of invoking @p f(@p args...).
     * @throws std::runtime_error if the pool has already been stopped.
     */
    template <typename F, typename... Args>
    auto Enqueue(F&& f, Args&&... args) 
        -> std::future<std::invoke_result_t<F, Args...>>
    {
        using ReturnType = std::invoke_result_t<F, Args...>;

        auto task = std::make_shared<std::packaged_task<ReturnType()>>(
            [func = std::forward<F>(f), ...capturedArgs = std::forward<Args>(args)]() mutable {
                return std::invoke(std::move(func), std::move(capturedArgs)...);
            }
        );

        std::future<ReturnType> result = task->get_future();

        {
            std::unique_lock<std::mutex> lock(m_queueMutex);
            if (m_stop.load(std::memory_order_acquire))
            {
                throw std::runtime_error("[ThreadPool] Enqueue called on stopped ThreadPool");
            }

            m_tasks.emplace([task]() {
                (*task)();
            });
            m_pendingCount.fetch_add(1, std::memory_order_relaxed);
        }

        m_condition.notify_one();
        return result;
    }

    /**
     * @brief Enqueues a fire-and-forget task without `std::packaged_task` allocation overhead.
     * @param task Void callable to execute asynchronously.
     */
    void EnqueueDetached(std::function<void()> task);

    /**
     * @brief Blocks the calling thread until all currently queued and running tasks complete.
     */
    void WaitAll();

    /**
     * @brief Signals all worker threads to terminate and joins them.
     */
    void Stop();

    /** @brief Returns the number of tasks waiting in the queue. @return Pending task count. */
    [[nodiscard]] size_t GetPendingTasks() const noexcept;
    /** @brief Returns the number of tasks currently executing on worker threads. @return Active task count. */
    [[nodiscard]] size_t GetActiveTasks() const noexcept;
    /** @brief Returns the total number of worker threads owned by this pool. @return Worker count. */
    [[nodiscard]] size_t GetWorkerCount() const noexcept;
    /** @brief Returns whether the pool is still accepting tasks. @return `true` if running, `false` if stopped. */
    [[nodiscard]] bool   IsRunning() const noexcept;

private:
    void WorkerLoop();

    std::vector<std::thread>          m_workers;
    std::queue<std::function<void()>> m_tasks;

    mutable std::mutex               m_queueMutex;
    std::condition_variable          m_condition;
    std::condition_variable          m_finishedCondition;

    std::atomic<bool>                m_stop{false};
    std::atomic<size_t>              m_pendingCount{0};
    std::atomic<size_t>              m_activeCount{0};
};
