#include "swan/runtime.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <new>
#include <thread>
#include <utility>
#include <vector>

namespace {

struct ParallelGroup {
    SwanRuntimeContext* context{nullptr};
    std::uint64_t end{0};
    std::uint64_t grain{1};
    std::atomic<std::uint64_t> next{0};
    std::atomic<std::uint64_t> pendingWorkers{0};
    std::atomic<bool> failed{false};
    SwanRuntimeParallelForCallback callback{nullptr};
    void* userData{nullptr};
    std::mutex mutex;
    std::condition_variable changed;
};

struct ExecutorTask {
    std::shared_ptr<ParallelGroup> group;
};

struct ExecutorWorker {
    std::mutex mutex;
    std::deque<ExecutorTask> tasks;
    std::thread thread;
};

thread_local std::array<const void*, 64> activeExecutorCallbacks{};
thread_local std::size_t activeExecutorDepth = 0;

bool executorActiveOnCurrentThread(const void* executor) noexcept {
    for (std::size_t i = 0; i < activeExecutorDepth; ++i)
        if (activeExecutorCallbacks[i] == executor) return true;
    return false;
}

} // namespace

struct SwanRuntimeExecutor {
    std::uint32_t concurrency{1};
    std::vector<std::unique_ptr<ExecutorWorker>> workers;
    std::mutex wakeMutex;
    std::condition_variable wake;
    std::mutex stateMutex;
    std::condition_variable stateChanged;
    std::uint64_t activeCalls{0};
    bool closing{false};
    bool stopping{false};
};

namespace {

bool takeTask(SwanRuntimeExecutor* executor, std::size_t workerIndex,
              ExecutorTask& output) {
    const std::size_t count = executor->workers.size();
    if (count == 0) return false;

    if (workerIndex < count) {
        auto& own = *executor->workers[workerIndex];
        std::lock_guard<std::mutex> lock(own.mutex);
        if (!own.tasks.empty()) {
            output = std::move(own.tasks.back());
            own.tasks.pop_back();
            return true;
        }
    }

    const std::size_t start = workerIndex < count ? workerIndex + 1 : 0;
    for (std::size_t offset = 0; offset < count; ++offset) {
        const std::size_t victim = (start + offset) % count;
        if (victim == workerIndex) continue;
        auto& queue = *executor->workers[victim];
        std::lock_guard<std::mutex> lock(queue.mutex);
        if (!queue.tasks.empty()) {
            output = std::move(queue.tasks.front());
            queue.tasks.pop_front();
            return true;
        }
    }
    return false;
}

bool reserveRange(ParallelGroup& group, std::uint64_t& first,
                  std::uint64_t& last) noexcept {
    std::uint64_t observed = group.next.load(std::memory_order_relaxed);
    for (;;) {
        if (observed >= group.end) return false;
        const std::uint64_t remaining = group.end - observed;
        const std::uint64_t next = remaining <= group.grain
            ? group.end : observed + group.grain;
        if (group.next.compare_exchange_weak(observed, next,
                                              std::memory_order_relaxed,
                                              std::memory_order_relaxed)) {
            first = observed;
            last = next;
            return true;
        }
    }
}

void runGroup(const std::shared_ptr<ParallelGroup>& group,
              SwanRuntimeExecutor* executor) noexcept {
    SwanRuntimeContext* previousContext = nullptr;
    bool taskRegistered = false;
    if (group->context) {
        taskRegistered = swan_runtime_task_enter(group->context) != 0;
        if (!taskRegistered) {
            group->failed.store(true, std::memory_order_release);
            return;
        }
        previousContext = swan_runtime_set_current(group->context);
    }

    if (activeExecutorDepth == activeExecutorCallbacks.size()) {
        group->failed.store(true, std::memory_order_release);
        if (taskRegistered) {
            swan_runtime_set_current(previousContext);
            swan_runtime_task_leave(group->context);
        }
        return;
    }
    activeExecutorCallbacks[activeExecutorDepth++] = executor;
    try {
        while (!group->failed.load(std::memory_order_acquire)) {
            if (group->context && !swan_runtime_check(group->context)) {
                group->failed.store(true, std::memory_order_release);
                break;
            }
            std::uint64_t first = 0;
            std::uint64_t last = 0;
            if (!reserveRange(*group, first, last)) break;
            for (std::uint64_t index = first; index < last; ++index) {
                if (group->failed.load(std::memory_order_relaxed)) break;
                group->callback(index, group->userData);
            }
        }
    } catch (...) {
        group->failed.store(true, std::memory_order_release);
        if (group->context)
            swan_runtime_set_error(group->context, SWAN_RUNTIME_ERROR_HOST,
                                   "Parallel callback threw an exception", 0, 0);
    }
    activeExecutorCallbacks[--activeExecutorDepth] = nullptr;

    if (taskRegistered) {
        swan_runtime_set_current(previousContext);
        swan_runtime_task_leave(group->context);
    }
}

void workerMain(SwanRuntimeExecutor* executor, std::size_t workerIndex) {
    for (;;) {
        ExecutorTask task;
        if (takeTask(executor, workerIndex, task)) {
            runGroup(task.group, executor);
            task.group->pendingWorkers.fetch_sub(1, std::memory_order_acq_rel);
            task.group->changed.notify_all();
            continue;
        }

        std::unique_lock<std::mutex> lock(executor->wakeMutex);
        executor->wake.wait(lock, [&] {
            if (executor->stopping) return true;
            for (const auto& worker : executor->workers) {
                std::lock_guard<std::mutex> queueLock(worker->mutex);
                if (!worker->tasks.empty()) return true;
            }
            return false;
        });
        if (executor->stopping) return;
    }
}

bool startWorkersLocked(SwanRuntimeExecutor* executor) {
    if (!executor->workers.empty()) return true;
    const std::size_t backgroundWorkers =
        static_cast<std::size_t>(executor->concurrency > 1
            ? executor->concurrency - 1 : 0);
    try {
        executor->workers.reserve(backgroundWorkers);
        for (std::size_t i = 0; i < backgroundWorkers; ++i)
            executor->workers.emplace_back(std::make_unique<ExecutorWorker>());
        for (std::size_t i = 0; i < backgroundWorkers; ++i)
            executor->workers[i]->thread = std::thread(workerMain, executor, i);
    } catch (...) {
        {
            std::lock_guard<std::mutex> lock(executor->wakeMutex);
            executor->stopping = true;
        }
        executor->wake.notify_all();
        for (auto& worker : executor->workers)
            if (worker->thread.joinable()) worker->thread.join();
        executor->workers.clear();
        executor->stopping = false;
        return false;
    }
    return true;
}

void finishCall(SwanRuntimeExecutor* executor) {
    std::lock_guard<std::mutex> lock(executor->stateMutex);
    if (executor->activeCalls) --executor->activeCalls;
    executor->stateChanged.notify_all();
}

} // namespace

extern "C" SwanRuntimeExecutor* swan_runtime_executor_create(
    std::uint32_t workerCount) {
    if (workerCount == 0) {
        const unsigned detected = std::thread::hardware_concurrency();
        workerCount = detected == 0 ? 1u : static_cast<std::uint32_t>(detected);
    }
    // Bound accidental oversubscription and pathological host configuration.
    workerCount = std::max<std::uint32_t>(1, std::min<std::uint32_t>(workerCount, 256));

    auto* executor = new (std::nothrow) SwanRuntimeExecutor();
    if (!executor) return nullptr;
    executor->concurrency = workerCount;
    // Worker threads are created only when the first parallel operation is
    // submitted. Creating an executor alone has no thread or scheduler cost.
    return executor;
}

extern "C" std::uint32_t swan_runtime_executor_worker_count(
    const SwanRuntimeExecutor* executor) {
    return executor ? executor->concurrency : 0;
}

extern "C" std::int32_t swan_runtime_executor_parallel_for(
    SwanRuntimeExecutor* executor, SwanRuntimeContext* context,
    std::uint64_t begin, std::uint64_t end, std::uint64_t grain,
    SwanRuntimeParallelForCallback callback, void* userData) {
    if (!executor || !callback || end < begin) return 0;
    if (begin == end) return 1;

    const std::uint64_t count = end - begin;
    const bool adaptiveGrain = grain == 0;
    if (adaptiveGrain) {
        const std::uint64_t targetTasks =
            static_cast<std::uint64_t>(executor->concurrency) * 8;
        grain = std::max<std::uint64_t>(
            1, count / std::max<std::uint64_t>(1, targetTasks));
    }
    grain = std::max<std::uint64_t>(1, grain);
    const std::uint64_t chunkCount = 1 + (count - 1) / grain;
    // Avoid creating an entire hardware-sized pool for tiny adaptive loops.
    // Once a pool exists it remains available to later small submissions; an
    // explicit grain opts into parallel execution whenever it creates >1 chunk.
    const bool shouldStartWorkers =
        adaptiveGrain ? chunkCount >= executor->concurrency : chunkCount > 1;
    std::size_t backgroundWorkers = 0;

    {
        std::lock_guard<std::mutex> lock(executor->stateMutex);
        if (executor->closing) return 0;
        ++executor->activeCalls;
        if (executor->workers.empty() && shouldStartWorkers &&
            !startWorkersLocked(executor)) {
            --executor->activeCalls;
            executor->stateChanged.notify_all();
            return 0;
        }
        // Capture the stable pool size under the state lock. A concurrent
        // first large submission may initialize the pool after a tiny call
        // elects to run serially; that call must not race on vector growth.
        backgroundWorkers = executor->workers.size();
    }

    bool callerRegistered = false;
    SwanRuntimeContext* previousContext = nullptr;
    if (context) {
        callerRegistered = swan_runtime_task_enter(context) != 0;
        if (!callerRegistered) {
            finishCall(executor);
            return 0;
        }
        previousContext = swan_runtime_set_current(context);
    }

    std::shared_ptr<ParallelGroup> group;
    try {
        group = std::make_shared<ParallelGroup>();
    } catch (...) {
        if (callerRegistered) {
            swan_runtime_set_current(previousContext);
            swan_runtime_task_leave(context);
        }
        finishCall(executor);
        return 0;
    }
    group->context = context;
    group->end = end;
    group->next.store(begin, std::memory_order_relaxed);
    group->callback = callback;
    group->userData = userData;
    group->grain = grain;

    {
        // Pair queue publication with the condition-variable mutex so a
        // worker cannot miss the transition from an empty queue to nonempty.
        std::lock_guard<std::mutex> wakeLock(executor->wakeMutex);
        for (std::size_t i = 0; i < backgroundWorkers; ++i) {
            auto& queue = *executor->workers[i];
            group->pendingWorkers.fetch_add(1, std::memory_order_relaxed);
            try {
                std::lock_guard<std::mutex> queueLock(queue.mutex);
                queue.tasks.push_back({group});
            } catch (...) {
                group->pendingWorkers.fetch_sub(1, std::memory_order_relaxed);
                group->failed.store(true, std::memory_order_release);
                break;
            }
        }
    }
    executor->wake.notify_all();

    // The submitting thread participates. This avoids a worker-count-sized
    // oversubscription and lets nested parallel loops make progress.
    runGroup(group, executor);

    while (group->pendingWorkers.load(std::memory_order_acquire) != 0) {
        ExecutorTask task;
        if (takeTask(executor, executor->workers.size(), task)) {
            runGroup(task.group, executor);
            task.group->pendingWorkers.fetch_sub(1, std::memory_order_acq_rel);
            task.group->changed.notify_all();
        } else {
            std::unique_lock<std::mutex> lock(group->mutex);
            group->changed.wait_for(lock, std::chrono::milliseconds(1), [&] {
                return group->pendingWorkers.load(std::memory_order_acquire) == 0;
            });
        }
    }

    const bool success = !group->failed.load(std::memory_order_acquire);
    if (callerRegistered) {
        swan_runtime_set_current(previousContext);
        swan_runtime_task_leave(context);
    }
    finishCall(executor);
    return success ? 1 : 0;
}

extern "C" std::int32_t swan_runtime_executor_destroy(
    SwanRuntimeExecutor* executor) {
    if (!executor) return 1;
    // Destruction from a callback would wait for the call that is executing
    // that callback. Reject it instead of deadlocking the worker pool.
    if (executorActiveOnCurrentThread(executor)) return 0;

    {
        std::unique_lock<std::mutex> lock(executor->stateMutex);
        executor->closing = true;
        executor->stateChanged.wait(lock, [&] { return executor->activeCalls == 0; });
    }
    {
        std::lock_guard<std::mutex> lock(executor->wakeMutex);
        executor->stopping = true;
    }
    executor->wake.notify_all();
    for (auto& worker : executor->workers)
        if (worker->thread.joinable()) worker->thread.join();
    delete executor;
    return 1;
}
