#include "swan/runtime.h"

#include <algorithm>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <thread>
#include <vector>

namespace {

struct CountState {
    std::vector<std::atomic<unsigned>>* visits;
    std::atomic<std::uint64_t>* sum;
};

void countIndex(std::uint64_t index, void* data) {
    auto& state = *static_cast<CountState*>(data);
    (*state.visits)[static_cast<std::size_t>(index)].fetch_add(1);
    state.sum->fetch_add(index, std::memory_order_relaxed);
}

struct ParallelismState {
    std::atomic<unsigned> active{0};
    std::atomic<unsigned> maximum{0};
};

void measureParallelism(std::uint64_t, void* data) {
    auto& state = *static_cast<ParallelismState*>(data);
    const unsigned active = state.active.fetch_add(1) + 1;
    unsigned observed = state.maximum.load();
    while (observed < active &&
           !state.maximum.compare_exchange_weak(observed, active)) {}
    if (active == 1) {
        const auto deadline = std::chrono::steady_clock::now() +
                              std::chrono::milliseconds(250);
        while (state.active.load() < 2 &&
               std::chrono::steady_clock::now() < deadline)
            std::this_thread::yield();
    }
    std::this_thread::sleep_for(std::chrono::microseconds(100));
    state.active.fetch_sub(1);
}

struct NestedState {
    SwanRuntimeExecutor* executor;
    std::atomic<std::uint64_t> innerCount{0};
};

void countInner(std::uint64_t, void* data) {
    static_cast<NestedState*>(data)->innerCount.fetch_add(1);
}

void runNested(std::uint64_t index, void* data) {
    if (index != 0) return;
    auto& state = *static_cast<NestedState*>(data);
    assert(swan_runtime_executor_parallel_for(
        state.executor, nullptr, 0, 128, 2, countInner, &state));
}

struct CrossExecutorState {
    SwanRuntimeExecutor* outer;
    SwanRuntimeExecutor* inner;
    std::atomic<bool> outerDestroyRejected{false};
};

void attemptOuterDestroy(std::uint64_t index, void* data) {
    if (index != 0) return;
    auto& state = *static_cast<CrossExecutorState*>(data);
    state.outerDestroyRejected.store(
        !swan_runtime_executor_destroy(state.outer), std::memory_order_release);
}

void runCrossExecutorNested(std::uint64_t index, void* data) {
    if (index != 0) return;
    auto& state = *static_cast<CrossExecutorState*>(data);
    assert(swan_runtime_executor_parallel_for(
        state.inner, nullptr, 0, 8, 1, attemptOuterDestroy, &state));
}

struct ContextPropagationState {
    SwanRuntimeContext* context;
    std::atomic<std::uint64_t> calls{0};
    std::atomic<bool> valid{true};
};

void verifyContextPropagation(std::uint64_t, void* data) {
    auto& state = *static_cast<ContextPropagationState*>(data);
    if (swan_runtime_current() != state.context ||
        swan_runtime_generation(state.context) == 0)
        state.valid.store(false, std::memory_order_release);
    state.calls.fetch_add(1, std::memory_order_relaxed);
}

void cancelFromCallback(std::uint64_t, void* data) {
    swan_runtime_cancel(static_cast<SwanRuntimeContext*>(data));
}

void throwFromCallback(std::uint64_t, void*) {
    throw 1;
}

void rejectSelfDestroy(std::uint64_t index, void* data) {
    if (index == 0)
        assert(!swan_runtime_executor_destroy(
            static_cast<SwanRuntimeExecutor*>(data)));
}

struct BlockingState {
    std::atomic<bool> started{false};
    std::atomic<bool> release{false};
};

void blockUntilReleased(std::uint64_t, void* data) {
    auto& state = *static_cast<BlockingState*>(data);
    state.started.store(true, std::memory_order_release);
    while (!state.release.load(std::memory_order_acquire))
        std::this_thread::yield();
}

} // namespace

int main() {
    SwanRuntimeExecutor* executor = swan_runtime_executor_create(4);
    assert(executor);
    assert(swan_runtime_executor_worker_count(executor) == 4);

    // Every index is executed exactly once and the reduction is deterministic.
    std::vector<std::atomic<unsigned>> visits(10000);
    for (auto& visit : visits) visit.store(0);
    std::atomic<std::uint64_t> sum{0};
    CountState countState{&visits, &sum};
    assert(swan_runtime_executor_parallel_for(
        executor, nullptr, 0, visits.size(), 7, countIndex, &countState));
    std::uint64_t expectedSum = 0;
    for (std::size_t i = 0; i < visits.size(); ++i) {
        assert(visits[i].load() == 1);
        expectedSum += i;
    }
    assert(sum.load() == expectedSum);

    // The submitting thread participates while background workers execute
    // independent chunks; the executor is not a serial callback queue.
    ParallelismState parallelism;
    assert(swan_runtime_executor_parallel_for(
        executor, nullptr, 0, 128, 1, measureParallelism, &parallelism));
    assert(parallelism.maximum.load() >= 2);

    // A worker may submit a nested loop and help execute queued work while it
    // waits, preventing worker-pool starvation.
    NestedState nested{executor};
    assert(swan_runtime_executor_parallel_for(
        executor, nullptr, 0, 8, 1, runNested, &nested));
    assert(nested.innerCount.load() == 128);

    // Nested callbacks on a different executor must still reject destruction
    // of the outer executor whose call stack is waiting for the nested loop.
    SwanRuntimeExecutor* innerExecutor = swan_runtime_executor_create(2);
    assert(innerExecutor);
    CrossExecutorState crossExecutor{executor, innerExecutor};
    assert(swan_runtime_executor_parallel_for(
        executor, nullptr, 0, 4, 1, runCrossExecutorNested, &crossExecutor));
    assert(crossExecutor.outerDestroyRejected.load(std::memory_order_acquire));
    assert(swan_runtime_executor_destroy(innerExecutor));

    // Empty ranges are successful no-ops; invalid ranges are rejected.
    assert(swan_runtime_executor_parallel_for(
        executor, nullptr, 4, 4, 0, countInner, &nested));
    assert(!swan_runtime_executor_parallel_for(
        executor, nullptr, 5, 4, 1, countInner, &nested));

    // Range reservation must not wrap at the uint64_t boundary.
    std::atomic<std::uint64_t> edgeCount{0};
    auto edgeCallback = [](std::uint64_t, void* data) {
        static_cast<std::atomic<std::uint64_t>*>(data)->fetch_add(1);
    };
    assert(swan_runtime_executor_parallel_for(
        executor, nullptr, UINT64_MAX - 4, UINT64_MAX, 3,
        edgeCallback, &edgeCount));
    assert(edgeCount.load() == 4);

    // A callback exception is contained at the C ABI and reported as failure;
    // the pool remains usable for subsequent calls.
    assert(!swan_runtime_executor_parallel_for(
        executor, nullptr, 0, 100, 1, throwFromCallback, nullptr));
    assert(swan_runtime_executor_parallel_for(
        executor, nullptr, 0, 10, 1, countInner, &nested));
    assert(nested.innerCount.load() == 138);

    // Multiple external submitters may use the same executor concurrently.
    std::atomic<std::uint64_t> concurrentCount{0};
    auto concurrentCallback = [](std::uint64_t, void* data) {
        static_cast<std::atomic<std::uint64_t>*>(data)->fetch_add(
            1, std::memory_order_relaxed);
    };
    std::atomic<bool> firstSubmitSucceeded{false};
    std::atomic<bool> secondSubmitSucceeded{false};
    std::thread firstSubmitter([&] {
        firstSubmitSucceeded.store(swan_runtime_executor_parallel_for(
            executor, nullptr, 0, 5000, 3, concurrentCallback, &concurrentCount));
    });
    std::thread secondSubmitter([&] {
        secondSubmitSucceeded.store(swan_runtime_executor_parallel_for(
            executor, nullptr, 0, 5000, 5, concurrentCallback, &concurrentCount));
    });
    firstSubmitter.join();
    secondSubmitter.join();
    assert(firstSubmitSucceeded.load());
    assert(secondSubmitSucceeded.load());
    assert(concurrentCount.load() == 10000);

    // Race a tiny adaptive call (which can stay caller-only) against the first
    // large submission (which initializes the pool). Both submissions must
    // observe a stable worker-pool snapshot.
    SwanRuntimeExecutor* lazyExecutor = swan_runtime_executor_create(4);
    assert(lazyExecutor);
    std::atomic<std::uint64_t> lazyCount{0};
    std::atomic<bool> startLazyCalls{false};
    std::atomic<bool> tinyCallSucceeded{false};
    std::atomic<bool> largeCallSucceeded{false};
    std::thread tinySubmitter([&] {
        while (!startLazyCalls.load(std::memory_order_acquire))
            std::this_thread::yield();
        tinyCallSucceeded.store(swan_runtime_executor_parallel_for(
            lazyExecutor, nullptr, 0, 2, 0, concurrentCallback, &lazyCount));
    });
    std::thread largeSubmitter([&] {
        while (!startLazyCalls.load(std::memory_order_acquire))
            std::this_thread::yield();
        largeCallSucceeded.store(swan_runtime_executor_parallel_for(
            lazyExecutor, nullptr, 0, 10000, 0, concurrentCallback, &lazyCount));
    });
    startLazyCalls.store(true, std::memory_order_release);
    tinySubmitter.join();
    largeSubmitter.join();
    assert(tinyCallSucceeded.load());
    assert(largeCallSucceeded.load());
    assert(lazyCount.load() == 10002);
    assert(swan_runtime_executor_destroy(lazyExecutor));

    // Executor destruction closes submission and drains active work before
    // joining its workers.
    SwanRuntimeExecutor* drainingExecutor = swan_runtime_executor_create(3);
    assert(drainingExecutor);
    BlockingState blocking;
    std::atomic<bool> parallelCallReturned{false};
    std::atomic<bool> destroyReturned{false};
    std::thread activeCall([&] {
        assert(swan_runtime_executor_parallel_for(
            drainingExecutor, nullptr, 0, 3, 1, blockUntilReleased, &blocking));
        parallelCallReturned.store(true, std::memory_order_release);
    });
    while (!blocking.started.load(std::memory_order_acquire))
        std::this_thread::yield();
    std::thread destroyer([&] {
        assert(swan_runtime_executor_destroy(drainingExecutor));
        destroyReturned.store(true, std::memory_order_release);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    assert(!destroyReturned.load(std::memory_order_acquire));
    blocking.release.store(true, std::memory_order_release);
    activeCall.join();
    destroyer.join();
    assert(parallelCallReturned.load(std::memory_order_acquire));
    assert(destroyReturned.load(std::memory_order_acquire));

    // Context cancellation propagates into active work and the enclosing call
    // returns only after all registered worker tasks have left the context.
    SwanRuntimeContext* context = swan_runtime_create(nullptr);
    assert(context);
    ContextPropagationState propagation{context};
    assert(swan_runtime_executor_parallel_for(
        executor, context, 0, 1000, 3, verifyContextPropagation, &propagation));
    assert(propagation.valid.load(std::memory_order_acquire));
    assert(propagation.calls.load(std::memory_order_relaxed) == 1000);
    assert(swan_runtime_current() == nullptr);
    assert(!swan_runtime_executor_parallel_for(
        executor, context, 0, 100, 1, throwFromCallback, nullptr));
    SwanRuntimeError callbackError{};
    assert(swan_runtime_get_error(context, &callbackError));
    assert(callbackError.kind == SWAN_RUNTIME_ERROR_HOST);
    swan_runtime_clear_error(context);
    assert(!swan_runtime_executor_parallel_for(
        executor, context, 0, 100000, 1, cancelFromCallback, context));
    assert(swan_runtime_is_cancelled(context));
    swan_runtime_destroy(context);

    // Self-destruction from a callback is rejected instead of deadlocking.
    assert(swan_runtime_executor_parallel_for(
        executor, nullptr, 0, 16, 1, rejectSelfDestroy, executor));
    assert(swan_runtime_executor_destroy(executor));

    // A single-worker executor runs on the caller and creates no background
    // thread; zero selects a bounded hardware-concurrency default.
    SwanRuntimeExecutor* serial = swan_runtime_executor_create(1);
    assert(serial && swan_runtime_executor_worker_count(serial) == 1);
    assert(swan_runtime_executor_parallel_for(
        serial, nullptr, 0, 3, 1, countInner, &nested));
    assert(swan_runtime_executor_destroy(serial));

    SwanRuntimeExecutor* automatic = swan_runtime_executor_create(0);
    assert(automatic);
    assert(swan_runtime_executor_worker_count(automatic) >= 1);
    assert(swan_runtime_executor_worker_count(automatic) <= 256);
    const auto automaticCountBefore = nested.innerCount.load();
    assert(swan_runtime_executor_parallel_for(
        automatic, nullptr, 0, 10, 0, countInner, &nested));
    assert(nested.innerCount.load() == automaticCountBefore + 10);
    assert(swan_runtime_executor_destroy(automatic));
    return 0;
}
