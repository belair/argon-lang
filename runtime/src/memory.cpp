#include "swan/runtime.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <mutex>
#include <memory>
#include <new>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace {

struct QuotaLease;

struct QuotaLeaseRegistry {
    std::mutex mutex;
    std::unordered_set<QuotaLease*> leases;

    bool add(QuotaLease* lease) noexcept {
        try {
            std::lock_guard<std::mutex> lock(mutex);
            return leases.insert(lease).second;
        } catch (...) {
            return false;
        }
    }

    void remove(QuotaLease* lease) noexcept {
        std::lock_guard<std::mutex> lock(mutex);
        leases.erase(lease);
    }
};

struct QuotaRegistryMap {
    std::mutex mutex;
    std::unordered_map<SwanRuntimeContext*, std::weak_ptr<QuotaLeaseRegistry>> entries;
};

QuotaRegistryMap& quotaRegistryMap() {
    // Lazy initialization avoids cross-translation-unit static constructor
    // ordering in executables linked against the runtime archive.
    static QuotaRegistryMap registries;
    return registries;
}

struct QuotaRegistryCacheEntry {
    SwanRuntimeContext* context{nullptr};
    std::uint64_t generation{0};
    std::shared_ptr<QuotaLeaseRegistry> registry;
};
thread_local std::array<QuotaRegistryCacheEntry, 4> quotaRegistryCache{};

struct QuotaLease {
    QuotaLease(SwanRuntimeContext* owner, std::uint64_t amount,
               std::shared_ptr<QuotaLeaseRegistry> ownerRegistry)
        : context(owner), bytes(amount), registry(std::move(ownerRegistry)) {}

    ~QuotaLease() {
        if (registry) registry->remove(this);
    }

    void release() noexcept {
        // Context teardown and object release serialize on this lease. The
        // registry owns no lease objects, so freeing an object unregisters
        // its lease immediately instead of retaining one cleanup closure per
        // allocation until the run ends.
        std::lock_guard<std::mutex> lock(mutex);
        SwanRuntimeContext* owner = context;
        context = nullptr;
        if (owner) swan_runtime_release_memory(owner, bytes);
    }

    SwanRuntimeContext* context;
    std::uint64_t bytes;
    std::shared_ptr<QuotaLeaseRegistry> registry;
    std::mutex mutex;
};

struct QuotaRegistryCleanupData {
    SwanRuntimeContext* context;
    std::shared_ptr<QuotaLeaseRegistry> registry;
};

void detachQuotaRegistry(void* data) {
    auto* holder = static_cast<QuotaRegistryCleanupData*>(data);
    if (!holder) return;
    SwanRuntimeContext* context = holder->context;
    auto registry = std::move(holder->registry);
    delete holder;
    {
        auto& registries = quotaRegistryMap();
        std::lock_guard<std::mutex> lock(registries.mutex);
        const auto found = registries.entries.find(context);
        if (found != registries.entries.end() && found->second.lock() == registry)
            registries.entries.erase(found);
    }
    // Holding the registry lock prevents a lease from being destroyed while
    // its raw pointer is visited. Lease release itself only takes its own
    // mutex and updates the still-live context's atomic accounting.
    std::lock_guard<std::mutex> lock(registry->mutex);
    for (QuotaLease* lease : registry->leases)
        if (lease) lease->release();
    registry->leases.clear();
}

std::shared_ptr<QuotaLeaseRegistry> quotaRegistryFor(SwanRuntimeContext* context) {
    if (!context) return {};
    const std::uint64_t generation = swan_runtime_generation(context);
    if (!generation) return {};

    QuotaRegistryCacheEntry* replacement = &quotaRegistryCache[0];
    for (auto& entry : quotaRegistryCache) {
        if (entry.context == context && entry.generation == generation &&
            entry.registry)
            return entry.registry;
        if (!entry.registry) replacement = &entry;
    }

    auto& registries = quotaRegistryMap();
    std::shared_ptr<QuotaLeaseRegistry> registry;
    {
        std::lock_guard<std::mutex> lock(registries.mutex);
        const auto found = registries.entries.find(context);
        if (found != registries.entries.end()) {
            registry = found->second.lock();
            if (!registry) registries.entries.erase(found);
        }

        if (!registry) {
            registry = std::make_shared<QuotaLeaseRegistry>();
            auto* cleanupData = new (std::nothrow) QuotaRegistryCleanupData{
                context, registry
            };
            if (!cleanupData) return {};
            try {
                registries.entries.emplace(context, registry);
            } catch (...) {
                delete cleanupData;
                return {};
            }
            if (!swan_runtime_add_cleanup(context, detachQuotaRegistry, cleanupData)) {
                registries.entries.erase(context);
                delete cleanupData;
                return {};
            }
        }
    }

    // The generation prevents address reuse from binding a new context to an
    // old, already-detached registry. The cached shared_ptr keeps the registry
    // object alive after teardown until this thread next changes contexts.
    *replacement = QuotaRegistryCacheEntry{context, generation, registry};
    return registry;
}

struct alignas(std::max_align_t) ObjectHeader {
    std::atomic<std::size_t> references{1};
    std::size_t size{0};
    void (*destroy)(void*){nullptr};
    std::shared_ptr<QuotaLease> quotaLease;
};

// A small C++-runtime-independent lock. The generated Swan executable links
// this runtime as a static archive; using pthread-backed shared_mutex here
// exposed an initialization-order failure in that link path. atomic_flag has
// a valid constant initializer and remains safe for concurrent registry access.
class RegistryMutex {
public:
    RegistryMutex() noexcept : flag_(ATOMIC_FLAG_INIT) {}
    RegistryMutex(const RegistryMutex&) = delete;
    RegistryMutex& operator=(const RegistryMutex&) = delete;

    void lock() noexcept {
        while (flag_.test_and_set(std::memory_order_acquire))
            std::this_thread::yield();
    }

    void unlock() noexcept {
        flag_.clear(std::memory_order_release);
    }

private:
    std::atomic_flag flag_;
};

struct AllocationShard {
    RegistryMutex mutex;
    std::unordered_map<void*, ObjectHeader*> entries;
};

// Sharding keeps unrelated objects from contending on one global registry
// lock while retaining safe validation of every externally supplied pointer.
constexpr std::size_t AllocationShardCount = 64;
std::array<AllocationShard, AllocationShardCount>& allocationShards() {
    // Initialize synchronization primitives on first runtime use. This avoids
    // depending on cross-translation-unit/global constructor ordering in
    // executables emitted and linked by the Swan compiler.
    static std::array<AllocationShard, AllocationShardCount> shards{};
    return shards;
}

AllocationShard& allocationShard(void* object) noexcept {
    const auto hash = std::hash<void*>{}(object);
    return allocationShards()[hash % AllocationShardCount];
}
std::atomic<std::uint64_t> liveBytes{0};
std::atomic<std::uint64_t> liveObjects{0};
std::atomic<std::uint64_t> peakBytes{0};
std::atomic<std::uint64_t> peakObjects{0};
std::atomic<std::uint64_t> allocationFailures{0};
std::atomic<std::uint64_t> invalidReferenceOperations{0};
std::atomic<std::uint64_t> referenceOverflows{0};

void updatePeak(std::atomic<std::uint64_t>& peak, std::uint64_t value) {
    auto observed = peak.load(std::memory_order_relaxed);
    while (observed < value &&
           !peak.compare_exchange_weak(observed, value,
                                       std::memory_order_relaxed,
                                       std::memory_order_relaxed)) {}
}

void reportAllocationFailure(SwanRuntimeContext* context, const char* message,
                             int32_t kind = SWAN_RUNTIME_ERROR_HOST) {
    // Call only while the caller holds a registered task lifetime.
    if (context) swan_runtime_set_error(context, kind, message, 0, 0);
}

} // namespace

extern "C" void* __swan_allocate(std::uint64_t requestedSize, void (*destroy)(void*)) {
    // Legacy managed allocations participate in the active run's heap quota.
    // One context cleanup detaches only currently live leases, avoiding a
    // cleanup-closure allocation for every object created during the run.
    SwanRuntimeContext* context = swan_runtime_current();
    bool taskEntered = false;
    std::shared_ptr<QuotaLease> quotaLease;
    if (context) {
        if (!swan_runtime_task_enter(context)) {
            allocationFailures.fetch_add(1, std::memory_order_relaxed);
            return nullptr;
        }
        taskEntered = true;
    }
    if (requestedSize > std::numeric_limits<std::size_t>::max() ||
        requestedSize > std::numeric_limits<std::size_t>::max() - sizeof(ObjectHeader)) {
        if (taskEntered) {
            reportAllocationFailure(context, "Managed allocation size overflow",
                                    SWAN_RUNTIME_ERROR_MEMORY_LIMIT);
            swan_runtime_task_leave(context);
        }
        allocationFailures.fetch_add(1, std::memory_order_relaxed);
        return nullptr;
    }
    if (context) {
        const uint64_t allocationCharge =
            requestedSize + static_cast<uint64_t>(sizeof(ObjectHeader));
        if (!swan_runtime_reserve_memory(context, allocationCharge)) {
            swan_runtime_task_leave(context);
            allocationFailures.fetch_add(1, std::memory_order_relaxed);
            return nullptr;
        }
        try {
            auto registry = quotaRegistryFor(context);
            if (registry) {
                quotaLease = std::make_shared<QuotaLease>(
                    context, allocationCharge, std::move(registry));
                if (!quotaLease->registry->add(quotaLease.get()))
                    quotaLease.reset();
            }
        } catch (...) {
            quotaLease.reset();
        }
        if (!quotaLease) {
            swan_runtime_release_memory(context, allocationCharge);
            reportAllocationFailure(context,
                                    "Unable to register managed allocation quota lease");
            swan_runtime_task_leave(context);
            allocationFailures.fetch_add(1, std::memory_order_relaxed);
            return nullptr;
        }
    }

    const auto size = static_cast<std::size_t>(requestedSize);
    void* allocation = std::malloc(sizeof(ObjectHeader) + size);
    if (!allocation) {
        if (quotaLease) quotaLease->release();
        if (taskEntered)
            reportAllocationFailure(context, "Managed allocation failed");
        if (taskEntered) swan_runtime_task_leave(context);
        allocationFailures.fetch_add(1, std::memory_order_relaxed);
        return nullptr;
    }

    auto* header = new (allocation) ObjectHeader{};
    header->size = size;
    header->destroy = destroy;
    header->quotaLease = std::move(quotaLease);
    void* payload = static_cast<void*>(header + 1);
    if (size) std::memset(payload, 0, size);

    auto& shard = allocationShard(payload);
    try {
        std::lock_guard<RegistryMutex> lock(shard.mutex);
        const auto inserted = shard.entries.emplace(payload, header).second;
        if (!inserted) {
            if (header->quotaLease) header->quotaLease->release();
            header->~ObjectHeader();
            std::free(allocation);
            if (taskEntered)
                reportAllocationFailure(context, "Managed allocation registry collision");
            if (taskEntered) swan_runtime_task_leave(context);
            allocationFailures.fetch_add(1, std::memory_order_relaxed);
            return nullptr;
        }
    } catch (...) {
        if (header->quotaLease) header->quotaLease->release();
        header->~ObjectHeader();
        std::free(allocation);
        if (taskEntered)
            reportAllocationFailure(context, "Managed allocation registry failed");
        if (taskEntered) swan_runtime_task_leave(context);
        allocationFailures.fetch_add(1, std::memory_order_relaxed);
        return nullptr;
    }

    const auto bytes = liveBytes.fetch_add(size, std::memory_order_relaxed) + size;
    const auto objects = liveObjects.fetch_add(1, std::memory_order_relaxed) + 1;
    updatePeak(peakBytes, bytes);
    updatePeak(peakObjects, objects);
    if (taskEntered) swan_runtime_task_leave(context);
    return payload;
}

extern "C" void __swan_retain(void* object) {
    if (!object) return;
    auto& shard = allocationShard(object);
    std::lock_guard<RegistryMutex> lock(shard.mutex);
    const auto found = shard.entries.find(object);
    if (found == shard.entries.end()) {
        invalidReferenceOperations.fetch_add(1, std::memory_order_relaxed);
        return;
    }

    auto& references = found->second->references;
    auto count = references.load(std::memory_order_relaxed);
    for (;;) {
        // A zero count is the terminal state of an object whose final release
        // won the race. Never resurrect it while it is awaiting registry removal.
        if (count == 0) {
            invalidReferenceOperations.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        if (count == std::numeric_limits<std::size_t>::max()) {
            referenceOverflows.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        if (references.compare_exchange_weak(count, count + 1,
                                             std::memory_order_relaxed,
                                             std::memory_order_relaxed))
            return;
    }
}

extern "C" void __swan_release(void* object) {
    if (!object) return;
    ObjectHeader* header = nullptr;
    bool finalRelease = false;
    {
        // Serialize registry lookup and reference-count transitions. The
        // atomic count still arbitrates ownership across independent callers.
        auto& shard = allocationShard(object);
        std::lock_guard<RegistryMutex> lock(shard.mutex);
        const auto found = shard.entries.find(object);
        if (found == shard.entries.end()) {
            invalidReferenceOperations.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        header = found->second;
        auto count = header->references.load(std::memory_order_relaxed);
        for (;;) {
            // Saturation is deliberately permanent: decrementing a saturated
            // count could eventually free an object with outstanding owners.
            if (count == std::numeric_limits<std::size_t>::max()) return;
            if (count == 0) {
                invalidReferenceOperations.fetch_add(1, std::memory_order_relaxed);
                return;
            }
            if (header->references.compare_exchange_weak(
                    count, count - 1, std::memory_order_acq_rel,
                    std::memory_order_relaxed)) {
                finalRelease = count == 1;
                break;
            }
        }
    }
    if (!finalRelease) return;

    {
        auto& shard = allocationShard(object);
        std::lock_guard<RegistryMutex> lock(shard.mutex);
        const auto found = shard.entries.find(object);
        if (found == shard.entries.end() || found->second != header) return;
        // The zero reference count prevents new retains/releases from touching
        // the payload while it waits for this exclusive shard removal.
        shard.entries.erase(found);
    }

    liveBytes.fetch_sub(header->size, std::memory_order_relaxed);
    liveObjects.fetch_sub(1, std::memory_order_relaxed);
    if (header->destroy) header->destroy(object);
    if (header->quotaLease) header->quotaLease->release();
    header->~ObjectHeader();
    std::free(header);
}

extern "C" void __swan_memory_stats(SwanMemoryStats* output) {
    if (!output) return;
    output->live_bytes = liveBytes.load(std::memory_order_relaxed);
    output->live_objects = liveObjects.load(std::memory_order_relaxed);
    output->peak_bytes = peakBytes.load(std::memory_order_relaxed);
    output->peak_objects = peakObjects.load(std::memory_order_relaxed);
    output->allocation_failures = allocationFailures.load(std::memory_order_relaxed);
    output->invalid_reference_operations =
        invalidReferenceOperations.load(std::memory_order_relaxed);
    output->reference_overflows = referenceOverflows.load(std::memory_order_relaxed);
}

extern "C" void __swan_memory_stats_reset_peak(void) {
    peakBytes.store(liveBytes.load(std::memory_order_relaxed), std::memory_order_relaxed);
    peakObjects.store(liveObjects.load(std::memory_order_relaxed), std::memory_order_relaxed);
}

extern "C" void __swan_destroy(void* object) {
    __swan_release(object);
}
