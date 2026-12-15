#include "swan/runtime.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <thread>
#include <vector>

namespace {
std::uint64_t destroyed = 0;
void destroyObject(void*) { ++destroyed; }
}

int main() {
    SwanMemoryStats before{};
    __swan_memory_stats(&before);
    assert(before.live_objects == 0);

    void* object = __swan_allocate(sizeof(std::size_t), destroyObject);
    assert(object && *static_cast<std::size_t*>(object) == 0);
    SwanMemoryStats allocated{};
    __swan_memory_stats(&allocated);
    assert(allocated.live_objects == 1);
    assert(allocated.live_bytes >= sizeof(std::size_t));
    SwanMemoryStatsV2 allocatedV2{};
    __swan_memory_stats_v2(&allocatedV2);
    assert(allocatedV2.version == 2);
    assert(allocatedV2.struct_size == sizeof(SwanMemoryStatsV2));
    assert(allocatedV2.live_objects == 1);
    assert(allocatedV2.live_payload_bytes == sizeof(std::size_t));
    assert(allocatedV2.live_header_bytes > 0);
    assert(allocatedV2.live_managed_bytes ==
           allocatedV2.live_payload_bytes + allocatedV2.live_header_bytes);
    assert(allocatedV2.peak_managed_bytes >= allocatedV2.live_managed_bytes);
    SwanMemoryStatsV3 allocatedV3{};
    __swan_memory_stats_v3(&allocatedV3);
    assert(allocatedV3.version == 3);
    assert(allocatedV3.struct_size == sizeof(SwanMemoryStatsV3));
    assert(allocatedV3.managed.live_managed_bytes ==
           allocatedV2.live_managed_bytes);
    assert(allocatedV3.allocator_reserved_bytes >=
           allocatedV3.managed.live_managed_bytes);
    assert(allocatedV3.allocator_cached_bytes == 0);
    assert(allocatedV3.allocator_peak_reserved_bytes >=
           allocatedV3.allocator_reserved_bytes);

    __swan_retain(object);
    __swan_release(object);
    assert(destroyed == 0);
    __swan_release(object);
    assert(destroyed == 1);
    SwanMemoryStatsV3 cachedV3{};
    __swan_memory_stats_v3(&cachedV3);
    assert(cachedV3.managed.live_managed_bytes == 0);
    assert(cachedV3.allocator_cached_bytes > 0);
    assert(cachedV3.allocator_peak_cached_bytes >=
           cachedV3.allocator_cached_bytes);
    const auto reservedBeforeReuse = cachedV3.allocator_reserved_bytes;
    const auto cachedBeforeReuse = cachedV3.allocator_cached_bytes;
    void* reused = __swan_allocate(sizeof(std::size_t), nullptr);
    assert(reused);
    SwanMemoryStatsV3 reusedV3{};
    __swan_memory_stats_v3(&reusedV3);
    assert(reusedV3.allocator_reserved_bytes == reservedBeforeReuse);
    assert(reusedV3.allocator_cached_bytes < cachedBeforeReuse);
    __swan_release(reused);

    // Exercise every documented size class at its exact block-capacity
    // boundary, including the largest cached class.
    constexpr std::size_t sizeClasses[] = {
        96, 128, 192, 256, 384, 512, 768, 1024,
        1536, 2048, 3072, 4096, 6144, 8192
    };
    const auto headerBytes = static_cast<std::size_t>(allocatedV2.live_header_bytes);
    for (const auto capacity : sizeClasses) {
        assert(capacity > headerBytes);
        const auto payloadBytes = capacity - headerBytes;
        void* firstBlock = __swan_allocate(payloadBytes, nullptr);
        void* secondBlock = __swan_allocate(payloadBytes, nullptr);
        assert(firstBlock && secondBlock);
        __swan_release(firstBlock);
        __swan_release(secondBlock);

        SwanMemoryStatsV3 classCached{};
        __swan_memory_stats_v3(&classCached);
        const auto reservedForClass = classCached.allocator_reserved_bytes;
        firstBlock = __swan_allocate(payloadBytes, nullptr);
        secondBlock = __swan_allocate(payloadBytes, nullptr);
        assert(firstBlock && secondBlock);
        SwanMemoryStatsV3 classReused{};
        __swan_memory_stats_v3(&classReused);
        assert(classReused.allocator_reserved_bytes == reservedForClass);
        __swan_release(firstBlock);
        __swan_release(secondBlock);
    }

    void* second = __swan_allocate(16, destroyObject);
    assert(second);
    __swan_destroy(second);
    assert(destroyed == 2);

    int stackValue = 0;
    __swan_retain(&stackValue);
    __swan_release(&stackValue);
    __swan_destroy(&stackValue);
    __swan_release(nullptr);
    __swan_retain(nullptr);

    // Concurrent retains/releases exercise the runtime's shared lookup path.
    void* shared = __swan_allocate(8, destroyObject);
    assert(shared);
    constexpr int threadCount = 8;
    constexpr int iterations = 10000;
    std::vector<std::thread> workers;
    for (int t = 0; t < threadCount; ++t) {
        __swan_retain(shared);
        workers.emplace_back([shared] {
            for (int i = 0; i < iterations; ++i) {
                __swan_retain(shared);
                __swan_release(shared);
            }
            __swan_release(shared);
        });
    }
    for (auto& worker : workers) worker.join();
    __swan_release(shared);

    // Concurrent independent allocation lifetimes exercise registry sharding,
    // not only contention on one shared object's reference counter.
    workers.clear();
    constexpr int allocationsPerThread = 2500;
    for (int t = 0; t < threadCount; ++t) {
        workers.emplace_back([] {
            for (int i = 0; i < allocationsPerThread; ++i) {
                void* item = __swan_allocate(
                    static_cast<std::uint64_t>((i % 64) + 1), nullptr
                );
                assert(item);
                __swan_retain(item);
                __swan_release(item);
                __swan_release(item);
            }
        });
    }
    for (auto& worker : workers) worker.join();

    // A final release may occur on a different thread than allocation. The
    // freeing thread owns the cache entry and flushes it when that thread exits.
    void* crossThreadFree = __swan_allocate(24, nullptr);
    assert(crossThreadFree);
    std::thread remoteFree([crossThreadFree] {
        __swan_release(crossThreadFree);
    });
    remoteFree.join();

    // Allocation/release churn catches leaks and runaway live-byte accounting.
    __swan_memory_stats_reset_peak();
    for (int i = 0; i < 20000; ++i) {
        void* item = __swan_allocate(static_cast<std::uint64_t>((i % 128) + 1), nullptr);
        assert(item);
        __swan_release(item);
    }
    SwanMemoryStats after{};
    __swan_memory_stats(&after);
    assert(after.live_objects == 0);
    assert(after.live_bytes == 0);
    SwanMemoryStatsV2 afterV2{};
    __swan_memory_stats_v2(&afterV2);
    assert(afterV2.live_payload_bytes == 0);
    assert(afterV2.live_header_bytes == 0);
    assert(afterV2.live_managed_bytes == 0);
    assert(afterV2.peak_payload_bytes >= 1);
    assert(afterV2.peak_header_bytes > 0);
    assert(afterV2.peak_managed_bytes >= afterV2.peak_payload_bytes +
                                           afterV2.peak_header_bytes);
    SwanMemoryStatsV3 afterV3{};
    __swan_memory_stats_v3(&afterV3);
    assert(afterV3.allocator_cached_bytes <= afterV3.allocator_reserved_bytes);
    assert(afterV3.allocator_reserved_bytes == afterV3.allocator_cached_bytes);
    // Two retained blocks per size class, summed across the 14 documented
    // classes, is the maximum cache footprint for this single test thread.
    assert(afterV3.allocator_cached_bytes <= 56896);
    assert(afterV3.allocator_peak_reserved_bytes >=
           afterV3.allocator_reserved_bytes);
    assert(afterV3.allocator_peak_cached_bytes >=
           afterV3.allocator_cached_bytes);
    assert(after.peak_objects >= 1);
    assert(after.peak_bytes >= 1);
    assert(after.allocation_failures == 0);
    assert(after.invalid_reference_operations >= 3);
    assert(after.reference_overflows == 0);

    // Overflow-sized allocations must fail cleanly rather than wrap.
    void* impossible = __swan_allocate(std::numeric_limits<std::uint64_t>::max(), nullptr);
    assert(impossible == nullptr);
    __swan_memory_stats(&after);
    assert(after.allocation_failures >= 1);
    assert(after.live_objects == 0);
    assert(after.live_bytes == 0);
    return 0;
}
