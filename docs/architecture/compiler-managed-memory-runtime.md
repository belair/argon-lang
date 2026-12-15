# Swan Compiler-Managed Memory and Multicore Runtime Architecture

Status: proposed target architecture and staged migration plan  
Scope: compiler ownership/lifetime analysis, allocation, event storage, task scheduling, and memory observability.

## Goals

1. Remove mandatory per-object reference counting from ordinary Swan values.
2. Make object lifetime decisions in the compiler wherever static analysis can prove them.
3. Preserve safe behavior for aliases, escaping values, async suspension, and concurrent tasks.
4. Execute explicitly parallel work across a bounded pool of CPU workers without a global interpreter lock.
5. Reduce per-allocation metadata and allocator contention.
6. Keep memory measurements honest by separating payload, allocator overhead, runtime overhead, and process RSS.
7. Preserve compatibility during migration; no runtime ABI or generated-code contract is removed until all compiler call sites and tests have migrated.

## Current repository baseline

The existing compiler already contains a MIR-level CMM pipeline with ownership, lifetime, borrow, escape, initialization, aggregate-layout, storage-planning, operation-generation, verification, and lowering stages. It also has a source-level CMM preprocessing/binding-lifetime pass. These are useful foundations, not proof that reference counting has already been eliminated.

The runtime retains `__swan_retain` and `__swan_release` as a compatibility path for values whose ownership is not yet statically proven. Reference transitions are serialized by the allocation-shard mutex, so the fallback counter is non-atomic and final release does not reacquire the shard lock. Allocation validation uses sharded flat open-addressed tables rather than a separately allocated hash node per live object. Context quota tracking uses intrusive object-header links and a shared per-context registry; it no longer allocates a separate quota-lease object or hash-set node per managed allocation. These changes reduce metadata overhead but do not constitute full removal of runtime reference counting.

The event log is already a compact contiguous byte stream with one-byte tags, little-endian fixed-width fields, and bounded length-prefixed text. Keep and harden this implementation rather than introducing another event representation. The current format is a typed event stream, not a universal serialization format.

The runtime currently exposes task-lifetime registration and bounded channels, but the public runtime surface inspected here does not establish a general worker-pool scheduler or work-stealing executor. Do not describe Swan as automatically using every CPU core until the scheduler and language-level parallel construct are implemented and tested.

## Target architecture

### 1. Compiler Managed Memory (CMM)

CMM is the default memory-lifetime system. Its central model is compile-time reference accounting: the compiler tracks ownership-producing definitions, aliases, transfers, and last uses across the control-flow graph, then emits deterministic cleanup. It resembles reference counting conceptually, but the counts and lifetime decisions are resolved during compilation rather than maintained by runtime increments/decrements. It is not a runtime collector.

Pipeline:

1. **Ownership analysis** classifies values as trivial, owned, borrowed, or unknown.
2. **Borrow analysis** proves non-owning uses and rejects borrows that escape their valid lifetime.
3. **Lifetime analysis** computes live ranges across the control-flow graph, including exceptional exits and async suspension.
4. **Escape analysis** distinguishes stack/region candidates from values that must outlive the current frame.
5. **Initialization analysis** tracks initialized and moved-from states along every control-flow edge.
6. **Storage planning** selects registers, stack slots, async frames, regions, or heap storage.
7. **Drop planning** emits deterministic destruction at last-use/lifetime boundaries and on every exit edge.
8. **CMM verification** checks ownership, initialization, alias, frame-layout, and cleanup invariants before lowering.
9. **LLVM lowering** emits direct storage operations and destructor calls. Ordinary uniquely owned values and compiler-proven borrows must not need runtime retain/decrement traffic. Runtime reference counting is a compatibility fallback only for legacy or explicitly shared ABI values while migration is incomplete.

Rules:

- Trivial scalar values have no drop operation.
- A uniquely owned local is destroyed at its proven last-use or scope boundary.
- Moves transfer ownership; the source becomes unavailable until reinitialized.
- The current MIR operation planner already recognizes a narrow move-out case: a fresh owned array/enum/task construction (or fresh string-producing binary operation) stored directly into symbol-backed storage, when its temporary has exactly one reachable use. It emits a compile-time `Transfer` operation instead of a runtime retain. This is not yet general source-level move semantics: aliases, repeated uses, borrowed values, and values crossing control-flow joins remain subject to conservative ownership handling. A compiler regression test covers direct fresh-array transfer.
- Borrows never extend the owner's lifetime.
- Returning or storing a value beyond its current frame promotes storage only when the value is owned; an escaping borrow is a compile-time error unless safely reborrowed from a longer-lived owner.
- Values live across suspension are placed in an async frame, with cleanup attached to cancellation, failure, and completion paths.
- Closures capture values by explicit inferred capture mode: borrow when proven safe, move when ownership transfers. A closure that outlives a borrowed capture must be rejected or require an explicit owned capture.
- Recursive and cyclic object graphs cannot be made safe merely by inserting ordinary destructor calls. The language must either disallow owning cycles, provide explicit weak/non-owning edges, or introduce a separately specified cycle-management facility. Do not silently retain reference counting as a hidden fallback.
- Unknown foreign/FFI ownership is handled by explicit ABI annotations or safe wrapper types; unknown must not be treated as trivial.

### 2. Allocation and storage hierarchy

Use the cheapest valid storage class:

1. **Registers/SSA values** for trivial, non-address-taken values.
2. **Stack slots** for non-escaping values, with lifetime-based slot reuse.
3. **Async frames** only for values live across suspension.
4. **Regions/arenas** for groups of values whose lifetimes end together.
5. **Heap allocations** for values that genuinely escape their owning frame or require stable shared identity.

Heap allocator design:

- Introduce size classes for common small allocations and page/span-backed slabs.
- Use thread-local allocation caches/regions to avoid a global lock on the common path.
- Refill caches from shared spans in batches.
- Keep large allocations on a separate direct path.
- Keep allocator metadata out of user payloads and make header size explicit and measurable.
- Do not add a per-object heap-allocated tracking node.
- Use intrusive metadata only when its lifetime and synchronization can be proven; avoid an intrusive global list if it creates teardown races or serializes every allocation.
- Keep quota accounting as an atomic charge/release operation. The allocation header should carry the minimum information required for deterministic accounting, or allocations should be charged/released by an owning region in batches.
- Make allocation failure and quota exhaustion deterministic and testable.

### 3. Concurrency and multicore execution

Swan's runtime target is multicore-first, with no global interpreter lock.

- A bounded worker pool is initialized lazily on first parallel work.
- Default worker count is the number of usable logical CPUs, with a configuration override.
- Logical tasks are lightweight queue entries/fibers, not one operating-system thread per task.
- Use work-stealing deques so idle workers can take independent tasks from busy workers.
- Keep task state, cancellation, panic propagation, and shutdown deterministic.
- Worker-local allocation regions reduce allocator contention.
- Shared mutable state requires synchronization or an ownership transfer; thread-safety must be represented in the type/semantic system.
- A normal sequential loop remains sequential. Parallel execution is explicit through a construct/API such as `parallel for`, task groups, or parallel iterators. The compiler may parallelize a loop only when independence and side-effect constraints are proven.
- Avoid oversubscription, unbounded task creation, false sharing, and hidden serialization.
- Host/UI callbacks that require main-thread affinity remain on the owning thread; they must not be run arbitrarily by worker threads.

The implementation should begin with a runtime executor API and tests. Language syntax and compiler lowering follow only after cancellation, task ownership, and shutdown semantics are stable.

### 4. Compact event and message representation

Retain the existing packed event-log design:

- One-byte tag followed by a tag-specific payload.
- Explicit little-endian encoding for multibyte integers.
- Length-prefixed bounded text.
- Zero-copy event views while the backing buffer remains alive.
- Validate all lengths and tags before advancing the iterator.
- Add a format version at the containing protocol/container boundary before persisting or exchanging streams across versions.
- Batch append and batch iteration are now exposed by the event-log API. Batch append validates the complete encoded stream before copying; batch iteration commits cursor progress only after a valid batch is decoded.
- Add reusable capacity growth only where a runtime-owned buffer is introduced; keep the current caller-owned fixed-capacity API valid.

Do not assume every event is nine bytes. The target is low average overhead for common events; payload size is tag-dependent.

### 5. Strings and collections

- Use compact string representations with inline storage for short strings where ABI and mutation semantics allow.
- Prefer contiguous arrays/vectors for sequential data.
- Use open-addressed hash tables for maps when tombstone/load-factor behavior is measured and tested.
- Separate capacity from length and avoid per-element allocations for ordinary arrays.
- Keep ownership/drop behavior explicit for nested managed elements.
- Avoid changing public collection layout without an ABI/versioning plan.

### 6. Runtime initialization and footprint

- Initialize scheduler, allocator caches, registries, and optional subsystems lazily.
- Keep the core runtime independent of UI and optional host integrations.
- Avoid static initialization dependencies across translation units.
- Keep LLVM compiler memory separate from the managed runtime heap and report it separately.
- Provide a production fast path with diagnostics disabled only where safety checks are not required for correctness; retain bounds, ownership, and synchronization guarantees.

### 7. Memory accounting and diagnostics

Expose separate counters for:

- live user payload bytes and objects;
- managed allocation bytes including object headers;
- allocator-reserved/committed bytes and fragmentation;
- per-thread/region cached bytes;
- runtime metadata and scheduler bytes;
- peak values for each category;
- process peak RSS as an external process metric.

Existing `SwanMemoryStats.live_bytes` continues to count payload bytes, while context quota reservation includes the object header. The additive `SwanMemoryStatsV2` / `__swan_memory_stats_v2` API reports live and peak payload bytes, header bytes, and combined managed-allocation bytes, alongside object and error counters. `SwanMemoryStatsV3` / `__swan_memory_stats_v3` adds current and peak allocator block-capacity bytes reserved from malloc, plus current and peak bytes retained in thread-local caches. Those allocator counters exclude malloc's own metadata, external fragmentation, unrelated runtime metadata, and process RSS. Version and structure-size fields let callers validate each returned layout. The legacy stats structure and semantics remain unchanged.

## Required safety invariants

- No object is destroyed while a valid owner or borrow can still access it.
- A moved-from value cannot be read or dropped as though it still owns the resource.
- Every owned initialized value is destroyed exactly once on all control-flow exits.
- No borrowed pointer is stored into a longer-lived location unless the owner is proven to outlive that location.
- Async cancellation and task failure execute the same ownership cleanup guarantees as normal completion.
- Cross-thread transfer is allowed only for values proven safe to transfer; shared access requires a safe synchronization contract.
- Runtime teardown waits for workers/tasks and detaches context-owned resources before freeing context memory.
- Any conservative fallback must preserve correctness and be visible in diagnostics/metrics; it must not quietly reintroduce per-object reference counting.

## Migration plan

### Phase 0 — Establish the baseline

- Add architecture and ABI documentation.
- Audit every generated retain/release site and classify it as ownership transfer, borrow, shared alias, replacement, or destruction.
- Add compiler tests for branch joins, loops, early returns, recursive calls, closures, async suspension/cancellation, aggregates, and FFI.
- Add runtime counters that expose actual header/metadata costs.

### Phase 1 — Make CMM authoritative

- Strengthen initialization/move/borrow verification.
- Perform compile-time reference accounting over SSA values and CFG edges; make ownership transfers and last-owner cleanup explicit in the plan.
- Elide runtime retain operations for compiler-proven short-lived receiver borrows whose source storage remains unchanged through their final use. The proof supports one basic block and straight-line CFG chains with unique successors/predecessors; branches, joins, loops, calls, stores, and suspension remain conservative boundaries.
- Record the backing storage local for each such borrow and feed that dependency into destruction liveness and storage-lifetime planning. The owner therefore remains alive through the alias's final receiver use; regression tests reject premature owner destruction.
- The CMM verifier checks that each borrowed alias is a non-dropping Load with a distinct symbol-backed owner and a reachable final use at a supported receiver operation before lowering; the analysis pass owns the conservative CFG and invalidation proof.
- Exercise both sides of the CFG boundary: a multi-block straight-line receiver borrow is elided, while a branch-shaped use remains owned until a path-sensitive CFG proof is available.
- Ensure all cleanup edges are generated and independently verified.
- Replace retain/release generation for statically proven unique ownership with direct ownership transfer and drop calls.
- Keep the legacy refcount runtime path temporarily for explicitly shared/legacy ABI values only.
- Add a compiler mode that fails if ordinary owned values still lower to retain/release.

### Phase 2 — Remove per-object quota leases

- Embed quota ownership in a compact `ObjectHeader` and use intrusive per-context quota links, eliminating the separate quota-lease allocation and per-object quota-registry node.
- Replace the per-object allocation-validation hash node with sharded open-addressed flat tables. Tables grow and compact per shard and use a mixed pointer hash so aligned payload addresses distribute across buckets.
- Keep quota accounting synchronized with context teardown and cross-thread final destruction.
- Test allocations racing with context shutdown, cross-thread final destruction, quota exhaustion, allocation-table churn, and context-address reuse.

### Phase 3 — Region and size-class allocation

The first bounded small-object allocator path is implemented:

- Adds size classes from 96 bytes through 8 KiB for the complete allocation block (header plus payload); larger objects use the direct malloc/free path.
- Uses two cached blocks per size class per thread. Allocation and same-thread free reuse blocks without a global allocator lock; cross-thread final frees enter the freeing thread's cache, so no remote-free queue is required.
- Thread exit flushes its cache to malloc. Cache capacity is bounded per thread, and excess freed blocks are returned immediately rather than allowing unbounded retention.
- Quota accounting continues to charge requested payload plus the Swan object header, not class padding. The V3 memory stats separately report block-capacity bytes reserved by this allocator and bytes held in thread-local caches.
- Tests cover same-class reuse without increasing reserved bytes, bounded cache accounting, multi-thread allocation/free churn, and zero live managed bytes after release.

Remaining allocator work includes region/arena APIs, batch refill, cache-pressure tuning, allocator-reserved fragmentation studies, and repeatable mixed-size/cross-thread benchmarks. The current counters report block capacities requested from malloc, not malloc's internal overhead or process RSS.

- Benchmark allocation-heavy, mixed-size, cross-thread, and long-lived workloads.
- Compare peak RSS, allocator-reserved bytes, payload bytes, throughput, and tail latency.

### Phase 4 — Multicore executor

The first runtime executor API is now implemented:

- `swan_runtime_executor_create` creates a bounded executor configuration; worker threads are started lazily on the first parallel operation. A zero worker count selects detected logical CPUs, capped at 256.
- `swan_runtime_executor_parallel_for` is a synchronous structured parallel loop. The submitting thread participates, and background workers use per-worker deques with work stealing. Workers dynamically claim bounded index ranges, avoiding one queue allocation per loop iteration.
- A zero grain selects an adaptive chunk size. Tiny adaptive ranges run on the submitting thread without starting a hardware-sized pool; larger ranges lazily start workers when the chunk count justifies it. Empty ranges are no-ops, invalid ranges fail, and range reservation is overflow-safe at the `uint64_t` boundary.
- Passing a runtime context registers the caller and worker tasks, propagates the context to worker TLS, checks cancellation between chunks, and makes context teardown wait for active work.
- Callback exceptions are contained at the C ABI and reported as a failed operation. Executor destruction waits for active calls; self-destruction from one of its callbacks is rejected to avoid deadlock.
- Tests cover exactly-once index execution, deterministic reduction, observed parallel overlap, nested parallel loops, cancellation/context teardown, callback failure recovery, self-destruction rejection, single-worker mode, and automatic worker selection.

Remaining executor work includes language syntax and compiler lowering, explicit task-group handles/futures, richer panic payload propagation, worker-local allocation regions, and broader starvation/oversubscription benchmarks. The current API is an explicit runtime primitive; it does not make ordinary sequential loops parallel automatically.

- Demonstrate scaling on independent workloads; do not infer parallelism from LLVM code generation.

### Phase 5 — Data representation and runtime footprint

- Optimize strings, arrays, maps, lazy context initialization, and optional runtime components.
- Add ABI/versioning policy for public layouts.
- Measure each change independently.

## Benchmark and acceptance criteria

Every phase must retain correctness tests and use reproducible benchmarks. Report:

- compile time separately from runtime;
- single-thread and multicore runtime separately;
- throughput and scaling efficiency;
- peak RSS and allocator-reserved memory;
- live payload and managed allocation bytes;
- allocation count and average/maximum allocation size;
- runtime metadata overhead;
- identical output/checksum for equivalent workloads.

Do not advertise a performance improvement from one run. Use warmups and repeated samples, publish median and dispersion, pin or record CPU/runtime configuration, and compile each benchmark workload in its own language.

## Compatibility policy

No public ABI is removed in the first CMM migration. Legacy retain/release entry points remain until all supported generated code, libraries, and FFI boundaries have migrated. The compiler and runtime must be version-compatible, and old objects must never be interpreted using a new header layout.
