#include "swan/runtime.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <limits>
#include <mutex>
#include <memory>
#include <new>
#include <thread>
#include <unordered_map>
#include <vector>
#include <utility>

namespace {

struct ObjectHeader;

struct QuotaAllocationRegistry {
    explicit QuotaAllocationRegistry(SwanRuntimeContext* owner) : context(owner) {}

    std::mutex mutex;
    SwanRuntimeContext* context{nullptr};
    ObjectHeader* head{nullptr};

    void add(ObjectHeader* header) noexcept;
    void release(ObjectHeader* header) noexcept;
};

struct QuotaRegistryMap {
    std::mutex mutex;
    std::unordered_map<SwanRuntimeContext*, std::weak_ptr<QuotaAllocationRegistry>> entries;
};

QuotaRegistryMap& quotaAllocationRegistryMap() {
    // Lazy initialization avoids cross-translation-unit static constructor
    // ordering in executables linked against the runtime archive.
    static QuotaRegistryMap registries;
    return registries;
}

struct QuotaAllocationCacheEntry {
    SwanRuntimeContext* context{nullptr};
    std::uint64_t generation{0};
    std::shared_ptr<QuotaAllocationRegistry> registry;
};
thread_local std::array<QuotaAllocationCacheEntry, 4> quotaAllocationRegistryCache{};



struct QuotaAllocationCleanupData {
    SwanRuntimeContext* context;
    std::shared_ptr<QuotaAllocationRegistry> registry;
};

void detachQuotaRegistry(void* data);

std::shared_ptr<QuotaAllocationRegistry> quotaAllocationRegistryFor(SwanRuntimeContext* context) {
    if (!context) return {};
    const std::uint64_t generation = swan_runtime_generation(context);
    if (!generation) return {};

    QuotaAllocationCacheEntry* replacement = &quotaAllocationRegistryCache[0];
    for (auto& entry : quotaAllocationRegistryCache) {
        if (entry.context == context && entry.generation == generation &&
            entry.registry)
            return entry.registry;
        if (!entry.registry) replacement = &entry;
    }

    auto& registries = quotaAllocationRegistryMap();
    std::shared_ptr<QuotaAllocationRegistry> registry;
    {
        std::lock_guard<std::mutex> lock(registries.mutex);
        const auto found = registries.entries.find(context);
        if (found != registries.entries.end()) {
            registry = found->second.lock();
            if (!registry) registries.entries.erase(found);
        }

        if (!registry) {
            registry = std::make_shared<QuotaAllocationRegistry>(context);
            auto* cleanupData = new (std::nothrow) QuotaAllocationCleanupData{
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
    *replacement = QuotaAllocationCacheEntry{context, generation, registry};
    return registry;
}

struct alignas(std::max_align_t) ObjectHeader {
    // Retain/release transitions are serialized by the owning allocation
    // shard, so this counter is intentionally non-atomic.
    std::size_t references{1};
    std::size_t size{0};
    void (*destroy)(void*){nullptr};
    std::shared_ptr<QuotaAllocationRegistry> quotaAllocationRegistry;
    ObjectHeader* quotaPrevious{nullptr};
    ObjectHeader* quotaNext{nullptr};
    std::size_t allocationCapacity{0};
    std::uint8_t allocationClass{0}; // zero denotes a direct large allocation
};

void QuotaAllocationRegistry::add(ObjectHeader* header) noexcept {
    if (!header) return;
    std::lock_guard<std::mutex> lock(mutex);
    header->quotaPrevious = nullptr;
    header->quotaNext = head;
    if (head) head->quotaPrevious = header;
    head = header;
}

void QuotaAllocationRegistry::release(ObjectHeader* header) noexcept {
    if (!header) return;
    std::lock_guard<std::mutex> lock(mutex);
    const bool linked = header->quotaPrevious || header->quotaNext || head == header;
    if (linked) {
        if (header->quotaPrevious)
            header->quotaPrevious->quotaNext = header->quotaNext;
        else
            head = header->quotaNext;
        if (header->quotaNext)
            header->quotaNext->quotaPrevious = header->quotaPrevious;
        header->quotaPrevious = nullptr;
        header->quotaNext = nullptr;
    }
    if (context) {
        const auto charge = static_cast<std::uint64_t>(
            header->size + sizeof(ObjectHeader));
        swan_runtime_release_memory(context, charge);
    }
}

void detachQuotaRegistry(void* data) {
    auto* holder = static_cast<QuotaAllocationCleanupData*>(data);
    if (!holder) return;
    SwanRuntimeContext* context = holder->context;
    auto registry = std::move(holder->registry);
    delete holder;
    {
        auto& registries = quotaAllocationRegistryMap();
        std::lock_guard<std::mutex> lock(registries.mutex);
        const auto found = registries.entries.find(context);
        if (found != registries.entries.end() && found->second.lock() == registry)
            registries.entries.erase(found);
    }
    // The intrusive list lives in complete ObjectHeader instances. The
    // registry lock serializes context teardown with each object's final
    // release and clears quota ownership before the context is destroyed.
    std::lock_guard<std::mutex> lock(registry->mutex);
    ObjectHeader* header = registry->head;
    registry->head = nullptr;
    SwanRuntimeContext* owner = registry->context;
    registry->context = nullptr;
    while (header) {
        ObjectHeader* next = header->quotaNext;
        header->quotaPrevious = nullptr;
        header->quotaNext = nullptr;
        if (owner) {
            const auto charge = static_cast<std::uint64_t>(
                header->size + sizeof(ObjectHeader));
            swan_runtime_release_memory(owner, charge);
        }
        header = next;
    }
}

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

struct AllocationEntry {
    void* object{nullptr};
    ObjectHeader* header{nullptr};
    std::uint8_t state{0}; // 0 = empty, 1 = occupied, 2 = tombstone
};

struct AllocationShard {
    RegistryMutex mutex;
    std::vector<AllocationEntry> entries;
    std::size_t size{0};
    std::size_t tombstones{0};
};

constexpr std::uint8_t AllocationEntryEmpty = 0;
constexpr std::uint8_t AllocationEntryOccupied = 1;
constexpr std::uint8_t AllocationEntryTombstone = 2;

std::size_t allocationPointerHash(void* object) noexcept {
    std::uint64_t value = static_cast<std::uint64_t>(
        reinterpret_cast<std::uintptr_t>(object));
    // Fold alignment-zero low bits into the hash before masking into a power-
    // of-two table. Raw pointer hashes cluster badly for aligned allocations.
    value ^= value >> 30;
    value *= 0xbf58476d1ce4e5b9ULL;
    value ^= value >> 27;
    value *= 0x94d049bb133111ebULL;
    value ^= value >> 31;
    return static_cast<std::size_t>(value);
}

void rehashAllocationShard(AllocationShard& shard, std::size_t capacity) {
    std::vector<AllocationEntry> replacement(capacity);
    const std::size_t mask = capacity - 1;
    for (const auto& entry : shard.entries) {
        if (entry.state != AllocationEntryOccupied) continue;
        std::size_t index = allocationPointerHash(entry.object) & mask;
        while (replacement[index].state == AllocationEntryOccupied)
            index = (index + 1) & mask;
        replacement[index] = entry;
    }
    shard.entries.swap(replacement);
    shard.tombstones = 0;
}

AllocationEntry* findAllocationEntry(AllocationShard& shard, void* object) noexcept {
    if (shard.entries.empty()) return nullptr;
    const std::size_t mask = shard.entries.size() - 1;
    std::size_t index = allocationPointerHash(object) & mask;
    for (std::size_t probes = 0; probes < shard.entries.size(); ++probes) {
        AllocationEntry& entry = shard.entries[index];
        if (entry.state == AllocationEntryEmpty) return nullptr;
        if (entry.state == AllocationEntryOccupied && entry.object == object)
            return &entry;
        index = (index + 1) & mask;
    }
    return nullptr;
}

bool insertAllocationEntry(AllocationShard& shard, void* object, ObjectHeader* header) {
    if (shard.entries.empty()) rehashAllocationShard(shard, 8);
    const std::size_t capacity = shard.entries.size();
    if (shard.size + shard.tombstones + 1 >= capacity - capacity / 4) {
        const bool canCompact = shard.tombstones > shard.size &&
                                shard.size + 1 < capacity / 2;
        if (canCompact) {
            rehashAllocationShard(shard, capacity);
        } else {
            if (capacity > std::numeric_limits<std::size_t>::max() / 2)
                throw std::bad_alloc();
            rehashAllocationShard(shard, capacity * 2);
        }
    }

    const std::size_t mask = shard.entries.size() - 1;
    std::size_t index = allocationPointerHash(object) & mask;
    std::size_t firstTombstone = shard.entries.size();
    for (std::size_t probes = 0; probes < shard.entries.size(); ++probes) {
        AllocationEntry& entry = shard.entries[index];
        if (entry.state == AllocationEntryOccupied && entry.object == object)
            return false;
        if (entry.state == AllocationEntryTombstone &&
            firstTombstone == shard.entries.size())
            firstTombstone = index;
        if (entry.state == AllocationEntryEmpty) {
            if (firstTombstone != shard.entries.size()) index = firstTombstone;
            AllocationEntry& destination = shard.entries[index];
            if (destination.state == AllocationEntryTombstone) --shard.tombstones;
            destination.object = object;
            destination.header = header;
            destination.state = AllocationEntryOccupied;
            ++shard.size;
            return true;
        }
        index = (index + 1) & mask;
    }
    return false;
}

bool eraseAllocationEntry(AllocationShard& shard, void* object) noexcept {
    AllocationEntry* entry = findAllocationEntry(shard, object);
    if (!entry) return false;
    entry->object = nullptr;
    entry->header = nullptr;
    entry->state = AllocationEntryTombstone;
    --shard.size;
    ++shard.tombstones;
    return true;
}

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
    const auto hash = allocationPointerHash(object);
    return allocationShards()[hash % AllocationShardCount];
}
std::atomic<std::uint64_t> liveBytes{0};
std::atomic<std::uint64_t> liveHeaderBytes{0};
std::atomic<std::uint64_t> liveManagedBytes{0};
std::atomic<std::uint64_t> liveObjects{0};
std::atomic<std::uint64_t> peakBytes{0};
std::atomic<std::uint64_t> peakHeaderBytes{0};
std::atomic<std::uint64_t> peakManagedBytes{0};
std::atomic<std::uint64_t> peakObjects{0};
std::atomic<std::uint64_t> allocationFailures{0};
std::atomic<std::uint64_t> invalidReferenceOperations{0};
std::atomic<std::uint64_t> referenceOverflows{0};
std::atomic<std::uint64_t> allocatorReservedBytes{0};
std::atomic<std::uint64_t> allocatorCachedBytes{0};
std::atomic<std::uint64_t> allocatorPeakReservedBytes{0};
std::atomic<std::uint64_t> allocatorPeakCachedBytes{0};

void updateAllocatorPeak(std::atomic<std::uint64_t>& peak,
                         std::uint64_t value) noexcept {
    auto observed = peak.load(std::memory_order_relaxed);
    while (observed < value &&
           !peak.compare_exchange_weak(observed, value,
                                       std::memory_order_relaxed,
                                       std::memory_order_relaxed)) {}
}

// Small allocations use bounded per-thread caches. Blocks are returned to
// the freeing thread, so cross-thread destruction requires no remote-free
// queue or allocator-global lock. Cache destructors return retained blocks
// to malloc when a worker thread exits.
constexpr std::array<std::size_t, 14> AllocationSizeClasses{{
    96, 128, 192, 256, 384, 512, 768, 1024,
    1536, 2048, 3072, 4096, 6144, 8192
}};
constexpr std::size_t AllocationCacheCapacity = 2;

struct ThreadAllocationCache {
    std::array<std::array<void*, AllocationCacheCapacity>,
               AllocationSizeClasses.size()> blocks{};
    std::array<std::size_t, AllocationSizeClasses.size()> counts{};

    ~ThreadAllocationCache() {
        for (std::size_t classIndex = 0;
             classIndex < AllocationSizeClasses.size(); ++classIndex) {
            const auto capacity = AllocationSizeClasses[classIndex];
            for (std::size_t i = 0; i < counts[classIndex]; ++i) {
                std::free(blocks[classIndex][i]);
                allocatorCachedBytes.fetch_sub(capacity, std::memory_order_relaxed);
                allocatorReservedBytes.fetch_sub(capacity, std::memory_order_relaxed);
            }
        }
    }
};

ThreadAllocationCache& threadAllocationCache() {
    thread_local ThreadAllocationCache cache;
    return cache;
}

std::uint8_t allocationClassFor(std::size_t requestedBytes) noexcept {
    for (std::size_t i = 0; i < AllocationSizeClasses.size(); ++i)
        if (requestedBytes <= AllocationSizeClasses[i])
            return static_cast<std::uint8_t>(i + 1);
    return 0;
}

std::size_t allocationClassCapacity(std::uint8_t allocationClass,
                                    std::size_t directSize) noexcept {
    return allocationClass == 0
        ? directSize
        : AllocationSizeClasses[static_cast<std::size_t>(allocationClass - 1)];
}

void* acquireAllocationBlock(std::size_t requestedBytes,
                             std::uint8_t& allocationClass,
                             std::size_t& capacity) noexcept {
    allocationClass = allocationClassFor(requestedBytes);
    capacity = allocationClassCapacity(allocationClass, requestedBytes);
    if (allocationClass != 0) {
        auto& cache = threadAllocationCache();
        const std::size_t index = static_cast<std::size_t>(allocationClass - 1);
        if (cache.counts[index] != 0) {
            void* block = cache.blocks[index][--cache.counts[index]];
            allocatorCachedBytes.fetch_sub(capacity, std::memory_order_relaxed);
            return block;
        }
    }
    void* block = std::malloc(capacity);
    if (block) {
        const auto reserved =
            allocatorReservedBytes.fetch_add(capacity, std::memory_order_relaxed) +
            capacity;
        updateAllocatorPeak(allocatorPeakReservedBytes, reserved);
    }
    return block;
}

void recycleAllocationBlock(void* block, std::uint8_t allocationClass,
                            std::size_t capacity) noexcept {
    if (!block) return;
    if (allocationClass != 0) {
        auto& cache = threadAllocationCache();
        const std::size_t index = static_cast<std::size_t>(allocationClass - 1);
        if (cache.counts[index] < AllocationCacheCapacity) {
            cache.blocks[index][cache.counts[index]++] = block;
            const auto cached =
                allocatorCachedBytes.fetch_add(capacity, std::memory_order_relaxed) +
                capacity;
            updateAllocatorPeak(allocatorPeakCachedBytes, cached);
            return;
        }
    }
    std::free(block);
    allocatorReservedBytes.fetch_sub(capacity, std::memory_order_relaxed);
}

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
    // Quota ownership is embedded in the object header and linked into the
    // context registry without allocating a per-object lease or list node.
    SwanRuntimeContext* context = swan_runtime_current();
    bool taskEntered = false;
    std::shared_ptr<QuotaAllocationRegistry> quotaAllocationRegistry;
    std::uint64_t allocationCharge = 0;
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
        allocationCharge = requestedSize + static_cast<std::uint64_t>(sizeof(ObjectHeader));
        if (!swan_runtime_reserve_memory(context, allocationCharge)) {
            swan_runtime_task_leave(context);
            allocationFailures.fetch_add(1, std::memory_order_relaxed);
            return nullptr;
        }
        quotaAllocationRegistry = quotaAllocationRegistryFor(context);
        if (!quotaAllocationRegistry) {
            swan_runtime_release_memory(context, allocationCharge);
            reportAllocationFailure(context,
                                    "Unable to register managed allocation quota");
            swan_runtime_task_leave(context);
            allocationFailures.fetch_add(1, std::memory_order_relaxed);
            return nullptr;
        }
    }

    const auto size = static_cast<std::size_t>(requestedSize);
    const std::size_t requestedBlockBytes = sizeof(ObjectHeader) + size;
    std::uint8_t allocationClass = 0;
    std::size_t allocationCapacity = 0;
    void* allocation = acquireAllocationBlock(
        requestedBlockBytes, allocationClass, allocationCapacity);
    if (!allocation) {
        if (context) swan_runtime_release_memory(context, allocationCharge);
        if (taskEntered)
            reportAllocationFailure(context, "Managed allocation failed");
        if (taskEntered) swan_runtime_task_leave(context);
        allocationFailures.fetch_add(1, std::memory_order_relaxed);
        return nullptr;
    }

    auto* header = new (allocation) ObjectHeader{};
    header->size = size;
    header->destroy = destroy;
    header->allocationCapacity = allocationCapacity;
    header->allocationClass = allocationClass;
    header->quotaAllocationRegistry = std::move(quotaAllocationRegistry);
    if (header->quotaAllocationRegistry) header->quotaAllocationRegistry->add(header);
    void* payload = static_cast<void*>(header + 1);
    if (size) std::memset(payload, 0, size);

    auto& shard = allocationShard(payload);
    try {
        std::lock_guard<RegistryMutex> lock(shard.mutex);
        const bool inserted = insertAllocationEntry(shard, payload, header);
        if (!inserted) {
            if (header->quotaAllocationRegistry) header->quotaAllocationRegistry->release(header);
            const auto failedClass = header->allocationClass;
            const auto failedCapacity = header->allocationCapacity;
            header->~ObjectHeader();
            recycleAllocationBlock(allocation, failedClass, failedCapacity);
            if (taskEntered)
                reportAllocationFailure(context, "Managed allocation registry collision");
            if (taskEntered) swan_runtime_task_leave(context);
            allocationFailures.fetch_add(1, std::memory_order_relaxed);
            return nullptr;
        }
    } catch (...) {
        if (header->quotaAllocationRegistry) header->quotaAllocationRegistry->release(header);
        const auto failedClass = header->allocationClass;
        const auto failedCapacity = header->allocationCapacity;
        header->~ObjectHeader();
        recycleAllocationBlock(allocation, failedClass, failedCapacity);
        if (taskEntered)
            reportAllocationFailure(context, "Managed allocation registry failed");
        if (taskEntered) swan_runtime_task_leave(context);
        allocationFailures.fetch_add(1, std::memory_order_relaxed);
        return nullptr;
    }

    const auto bytes = liveBytes.fetch_add(size, std::memory_order_relaxed) + size;
    const auto headerBytes =
        liveHeaderBytes.fetch_add(sizeof(ObjectHeader), std::memory_order_relaxed) +
        sizeof(ObjectHeader);
    const auto managedBytes =
        liveManagedBytes.fetch_add(size + sizeof(ObjectHeader),
                                   std::memory_order_relaxed) +
        size + sizeof(ObjectHeader);
    const auto objects = liveObjects.fetch_add(1, std::memory_order_relaxed) + 1;
    updatePeak(peakBytes, bytes);
    updatePeak(peakHeaderBytes, headerBytes);
    updatePeak(peakManagedBytes, managedBytes);
    updatePeak(peakObjects, objects);
    if (taskEntered) swan_runtime_task_leave(context);
    return payload;
}
extern "C" void __swan_retain(void* object) {
    if (!object) return;
    auto& shard = allocationShard(object);
    std::lock_guard<RegistryMutex> lock(shard.mutex);
    AllocationEntry* entry = findAllocationEntry(shard, object);
    if (!entry) {
        invalidReferenceOperations.fetch_add(1, std::memory_order_relaxed);
        return;
    }

    auto& references = entry->header->references;
    // Every reference transition is serialized by this allocation shard.
    // A plain increment is sufficient; an atomic RMW here duplicated the
    // synchronization already provided by the shard lock.
    if (references == 0) {
        invalidReferenceOperations.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    if (references == std::numeric_limits<std::size_t>::max()) {
        referenceOverflows.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    ++references;
}

extern "C" void __swan_release(void* object) {
    if (!object) return;
    ObjectHeader* header = nullptr;
    {
        auto& shard = allocationShard(object);
        std::lock_guard<RegistryMutex> lock(shard.mutex);
        AllocationEntry* entry = findAllocationEntry(shard, object);
        if (!entry) {
            invalidReferenceOperations.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        header = entry->header;
        std::size_t& references = header->references;
        // Retain and release both hold this same shard lock, so the count
        // transition and final registry removal are one indivisible operation.
        // This avoids an atomic decrement and a second lock acquisition on
        // the final-release path.
        if (references == std::numeric_limits<std::size_t>::max()) return;
        if (references == 0) {
            invalidReferenceOperations.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        --references;
        if (references != 0) return;
        if (!eraseAllocationEntry(shard, object)) {
            invalidReferenceOperations.fetch_add(1, std::memory_order_relaxed);
            return;
        }
    }

    liveBytes.fetch_sub(header->size, std::memory_order_relaxed);
    liveHeaderBytes.fetch_sub(sizeof(ObjectHeader), std::memory_order_relaxed);
    liveManagedBytes.fetch_sub(header->size + sizeof(ObjectHeader),
                               std::memory_order_relaxed);
    liveObjects.fetch_sub(1, std::memory_order_relaxed);
    if (header->destroy) header->destroy(object);
    if (header->quotaAllocationRegistry) header->quotaAllocationRegistry->release(header);
    const auto allocationClass = header->allocationClass;
    const auto allocationCapacity = header->allocationCapacity;
    header->~ObjectHeader();
    recycleAllocationBlock(header, allocationClass, allocationCapacity);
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

extern "C" void __swan_memory_stats_v2(SwanMemoryStatsV2* output) {
    if (!output) return;
    output->version = 2;
    output->struct_size = static_cast<std::uint32_t>(sizeof(SwanMemoryStatsV2));
    output->live_payload_bytes = liveBytes.load(std::memory_order_relaxed);
    output->live_header_bytes = liveHeaderBytes.load(std::memory_order_relaxed);
    output->live_managed_bytes = liveManagedBytes.load(std::memory_order_relaxed);
    output->peak_payload_bytes = peakBytes.load(std::memory_order_relaxed);
    output->peak_header_bytes = peakHeaderBytes.load(std::memory_order_relaxed);
    output->peak_managed_bytes = peakManagedBytes.load(std::memory_order_relaxed);
    output->live_objects = liveObjects.load(std::memory_order_relaxed);
    output->peak_objects = peakObjects.load(std::memory_order_relaxed);
    output->allocation_failures = allocationFailures.load(std::memory_order_relaxed);
    output->invalid_reference_operations =
        invalidReferenceOperations.load(std::memory_order_relaxed);
    output->reference_overflows = referenceOverflows.load(std::memory_order_relaxed);
}

extern "C" void __swan_memory_stats_v3(SwanMemoryStatsV3* output) {
    if (!output) return;
    output->version = 3;
    output->struct_size = static_cast<std::uint32_t>(sizeof(SwanMemoryStatsV3));
    __swan_memory_stats_v2(&output->managed);
    output->allocator_reserved_bytes =
        allocatorReservedBytes.load(std::memory_order_relaxed);
    output->allocator_cached_bytes =
        allocatorCachedBytes.load(std::memory_order_relaxed);
    output->allocator_peak_reserved_bytes =
        allocatorPeakReservedBytes.load(std::memory_order_relaxed);
    output->allocator_peak_cached_bytes =
        allocatorPeakCachedBytes.load(std::memory_order_relaxed);
}

extern "C" void __swan_memory_stats_reset_peak(void) {
    peakBytes.store(liveBytes.load(std::memory_order_relaxed), std::memory_order_relaxed);
    peakHeaderBytes.store(liveHeaderBytes.load(std::memory_order_relaxed),
                          std::memory_order_relaxed);
    peakManagedBytes.store(liveManagedBytes.load(std::memory_order_relaxed),
                           std::memory_order_relaxed);
    peakObjects.store(liveObjects.load(std::memory_order_relaxed), std::memory_order_relaxed);
    allocatorPeakReservedBytes.store(
        allocatorReservedBytes.load(std::memory_order_relaxed),
        std::memory_order_relaxed);
    allocatorPeakCachedBytes.store(
        allocatorCachedBytes.load(std::memory_order_relaxed),
        std::memory_order_relaxed);
}

extern "C" void __swan_destroy(void* object) {
    __swan_release(object);
}
