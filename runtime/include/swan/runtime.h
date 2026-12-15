#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define SWAN_NORETURN [[noreturn]]
extern "C" {
#else
#define SWAN_NORETURN _Noreturn
#endif

typedef struct SwanMemoryStats {
    uint64_t live_bytes;
    uint64_t live_objects;
    uint64_t peak_bytes;
    uint64_t peak_objects;
    uint64_t allocation_failures;
    uint64_t invalid_reference_operations;
    uint64_t reference_overflows;
} SwanMemoryStats;

/* Versioned accounting keeps the legacy stats ABI unchanged. Payload bytes
 * exclude ObjectHeader; managed bytes include payload plus ObjectHeader.
 * These values do not include malloc implementation overhead or RSS. */
typedef struct SwanMemoryStatsV2 {
    uint32_t version;
    uint32_t struct_size;
    uint64_t live_payload_bytes;
    uint64_t live_header_bytes;
    uint64_t live_managed_bytes;
    uint64_t peak_payload_bytes;
    uint64_t peak_header_bytes;
    uint64_t peak_managed_bytes;
    uint64_t live_objects;
    uint64_t peak_objects;
    uint64_t allocation_failures;
    uint64_t invalid_reference_operations;
    uint64_t reference_overflows;
} SwanMemoryStatsV2;

/* V3 adds allocator block/cached-byte accounting. Reserved bytes measure
 * requested block capacities retained from malloc by this allocator; they do
 * not include malloc metadata, fragmentation outside those blocks, or RSS. */
typedef struct SwanMemoryStatsV3 {
    uint32_t version;
    uint32_t struct_size;
    SwanMemoryStatsV2 managed;
    uint64_t allocator_reserved_bytes;
    uint64_t allocator_cached_bytes;
    uint64_t allocator_peak_reserved_bytes;
    uint64_t allocator_peak_cached_bytes;
} SwanMemoryStatsV3;

void __swan_memory_stats(SwanMemoryStats* output);
void __swan_memory_stats_v2(SwanMemoryStatsV2* output);
void __swan_memory_stats_v3(SwanMemoryStatsV3* output);
void __swan_memory_stats_reset_peak(void);
uint64_t __swan_monotonic_time_ns(void);

void* __swan_allocate(uint64_t size, void (*destroy)(void*));
void __swan_retain(void* object);
void __swan_release(void* object);
void __swan_destroy(void* object);
void* __swan_enum_new(uint64_t tag, uint64_t payload_count,
                       const uint64_t* payload, const uint8_t* managed);
uint32_t __swan_enum_tag(void* value);
int __swan_enum_equal(void* left, void* right);
void* __swan_task_new(const void* result, uint64_t result_size,
                      void (*retain)(void*), void (*release)(void*));
void __swan_task_get(void* task, void* output, uint64_t result_size);
void __swan_print(const char* value);
void __swan_log(const char* value);
void __swan_panic(const char* message);
void __swan_panic_at(const char* message, uint32_t line, uint32_t column);
char* __swan_string_concat(const char* left, const char* right);
int __swan_string_compare(const char* left, const char* right);
uint64_t __swan_string_length(const char* value);

#ifdef __cplusplus
void* __swan_array_new(uint64_t count, uint64_t element_size,
                       void (*retain)(void*) = nullptr,
                       void (*release)(void*) = nullptr);
#else
void* __swan_array_new(uint64_t count, uint64_t element_size,
                       void (*retain)(void*), void (*release)(void*));
#endif
void* __swan_array_element_ptr(void* array, uint64_t index);
void __swan_array_set(void* array, uint64_t index, const void* value);
void __swan_array_get(void* array, uint64_t index, void* output);
uint64_t __swan_array_length(void* array);

void* __swan_iterator_begin(void* array);
int __swan_iterator_has_next(void* iterator);
void __swan_iterator_next(void* iterator, void* output);


/* Runtime contexts provide per-execution limits and deterministic teardown. */
typedef struct SwanRuntimeContext SwanRuntimeContext;
typedef struct SwanRuntimeChannel SwanRuntimeChannel;
typedef struct SwanRuntimeExecutor SwanRuntimeExecutor;
typedef void (*SwanRuntimeParallelForCallback)(uint64_t index, void* user_data);
typedef void (*SwanRuntimeCleanup)(void* user_data);
typedef void (*SwanRuntimeCallback)(void* user_data);
typedef void (*SwanRuntimeLogHandler)(void* user_data, int32_t level,
                                      const char* message, uint64_t run_id,
                                      uint64_t trace_id, uint64_t span_id,
                                      const char* file_name, uint32_t line, uint32_t column);
typedef uint64_t (*SwanRuntimeClock)(void* user_data);

typedef enum SwanRuntimeErrorKind {
    SWAN_RUNTIME_ERROR_NONE = 0,
    SWAN_RUNTIME_ERROR_CANCELLED = 1,
    SWAN_RUNTIME_ERROR_TIMEOUT = 2,
    SWAN_RUNTIME_ERROR_STEP_LIMIT = 3,
    SWAN_RUNTIME_ERROR_MEMORY_LIMIT = 4,
    SWAN_RUNTIME_ERROR_STACK_LIMIT = 5,
    SWAN_RUNTIME_ERROR_CAPABILITY = 6,
    SWAN_RUNTIME_ERROR_QUEUE_FULL = 7,
    SWAN_RUNTIME_ERROR_HOST = 8,
    SWAN_RUNTIME_ERROR_PANIC = 9
} SwanRuntimeErrorKind;

typedef enum SwanRuntimeCapability {
    SWAN_CAPABILITY_FILESYSTEM = UINT64_C(1) << 0,
    SWAN_CAPABILITY_NETWORK = UINT64_C(1) << 1,
    SWAN_CAPABILITY_ENVIRONMENT = UINT64_C(1) << 2,
    SWAN_CAPABILITY_PROCESS = UINT64_C(1) << 3,
    SWAN_CAPABILITY_UI = UINT64_C(1) << 4
} SwanRuntimeCapability;

typedef struct SwanRuntimeConfig {
    uint64_t run_id;
    uint64_t trace_id;
    uint64_t span_id;
    uint64_t max_logs_per_run;    /* 0 means unlimited */
    uint64_t max_heap_bytes;       /* 0 unlimited; managed allocators charge fixed headers */
    uint64_t max_steps;            /* 0 means unlimited */
    uint64_t max_stack_depth;      /* 0 means unlimited */
    uint64_t timeout_ns;           /* 0 means no deadline */
    uint64_t max_pending_callbacks;/* 0 selects the default bound (1024) */
    uint64_t capabilities;         /* default-deny; zero grants nothing */
    uint64_t random_seed;          /* zero selects a fixed deterministic seed */
    SwanRuntimeClock clock;
    void* clock_user_data;
} SwanRuntimeConfig;

typedef struct SwanRuntimeFrame {
    char function_name[96];
    char file_name[160];
    uint32_t line;
    uint32_t column;
} SwanRuntimeFrame;
typedef void (*SwanRuntimeDebugHook)(void* user_data, const SwanRuntimeFrame* frame);

typedef struct SwanRuntimeError {
    int32_t kind;
    uint32_t line;
    uint32_t column;
    char message[256];
    uint32_t frame_count;
    SwanRuntimeFrame frames[32];
} SwanRuntimeError;

typedef struct SwanRuntimeMetrics {
    uint64_t run_id;
    uint64_t steps_consumed;
    uint64_t reserved_heap_bytes;      /* Includes fixed headers for runtime-managed allocations. */
    uint64_t peak_reserved_heap_bytes; /* Peak of the same quota-accounted total. */
    uint64_t callbacks_pending;
    uint64_t callbacks_rejected;
    uint64_t callbacks_executed;
    uint64_t errors;
    uint64_t started_at_ns;
    uint64_t elapsed_ns;
    uint64_t frame_count;
    uint64_t last_frame_ns;
    uint64_t peak_frame_ns;
    uint64_t logs_emitted;
    uint64_t logs_dropped;
} SwanRuntimeMetrics;

SwanRuntimeContext* swan_runtime_create(const SwanRuntimeConfig* config);
/* Destroy from outside the context's active tasks, callbacks, and safepoint hooks.
 * Duplicate calls are rejected by the runtime registry while the handle is
 * still unregistered. The pointer is invalid after destroy and must not be
 * reused; all other API calls must stop or register before teardown begins. */
void swan_runtime_destroy(SwanRuntimeContext* context);
/* Thread-local binding for generated code and host adapters. The caller must
 * unbind before destroying a context and restore nested bindings as needed. */
SwanRuntimeContext* swan_runtime_set_current(SwanRuntimeContext* context);
SwanRuntimeContext* swan_runtime_current(void);
/* Internal lifetime identity; callers must hold a registered task while reading. */
uint64_t swan_runtime_generation(SwanRuntimeContext* context);
/* Compiler-generated execution helpers. A null context is an unbounded no-op.
 * Without an instruction limit, generated code batches runtime polls and step
 * metrics, polling before a block would reach or cross 1024 IR steps since the
 * previous poll. A debugger/pause active at function entry selects per-block
 * polling; a request activated during execution is observed at the next
 * bounded poll. Configured step limits remain exact. */
int32_t swan_runtime_generated_enter(SwanRuntimeContext* context,
                                    const char* function_name, const char* file_name,
                                    uint32_t line, uint32_t column);
void swan_runtime_generated_leave(SwanRuntimeContext* context);
int32_t swan_runtime_generated_safepoint(SwanRuntimeContext* context);
uint32_t swan_runtime_generated_poll_interval(SwanRuntimeContext* context);
int32_t swan_runtime_generated_block_poll(SwanRuntimeContext* context,
    uint64_t completed_steps, uint64_t current_steps,
    const char* file_name, uint32_t line, uint32_t column);
/* Backward-compatible single-block entry helper. */
int32_t swan_runtime_generated_block_enter(SwanRuntimeContext* context,
    uint64_t steps, const char* file_name, uint32_t line, uint32_t column);
int32_t swan_runtime_generated_consume_steps(SwanRuntimeContext* context, uint64_t steps);
/* Main-entry helpers create/destroy a default context only when none is bound. */
SwanRuntimeContext* swan_runtime_generated_main_enter(void);
SwanRuntimeContext* swan_runtime_generated_main_enter_with_capabilities(uint64_t capabilities);
void swan_runtime_generated_main_leave(SwanRuntimeContext* context);
int32_t swan_runtime_add_cleanup(SwanRuntimeContext* context,
                                 SwanRuntimeCleanup cleanup, void* user_data);
void swan_runtime_cancel(SwanRuntimeContext* context);
/* Register long-running host/task work so destroy can cancel and drain it.
 * Pair enter/leave on the same thread; self-destruction is rejected. */
int32_t swan_runtime_task_enter(SwanRuntimeContext* context);
void swan_runtime_task_leave(SwanRuntimeContext* context);
void swan_runtime_request_pause(SwanRuntimeContext* context);
void swan_runtime_resume(SwanRuntimeContext* context);
/* Safepoints register their own active lifetime. Bracket broader host task
 * execution with task_enter/task_leave so teardown drains the full task. */
int32_t swan_runtime_safepoint(SwanRuntimeContext* context);
void swan_runtime_set_debugger_hook(SwanRuntimeContext* context,
                                    SwanRuntimeDebugHook hook, void* user_data);
void swan_runtime_record_frame(SwanRuntimeContext* context, uint64_t frame_duration_ns);
int32_t swan_runtime_is_cancelled(SwanRuntimeContext* context);
int32_t swan_runtime_check(SwanRuntimeContext* context);
int32_t swan_runtime_consume_steps(SwanRuntimeContext* context, uint64_t steps);
int32_t swan_runtime_enter_frame(SwanRuntimeContext* context,
                                 const char* function_name, const char* file_name,
                                 uint32_t line, uint32_t column);
/* Update the top frame from generated code while its task is registered.
 * A zero/zero source span preserves the last known line and column. */
int32_t swan_runtime_update_frame_location(SwanRuntimeContext* context,
                                           const char* file_name,
                                           uint32_t line, uint32_t column);
int32_t swan_runtime_generated_update_frame_location(
    SwanRuntimeContext* context, const char* file_name,
    uint32_t line, uint32_t column);
void swan_runtime_leave_frame(SwanRuntimeContext* context);
void swan_runtime_set_error(SwanRuntimeContext* context, int32_t kind,
                            const char* message, uint32_t line, uint32_t column);
int32_t swan_runtime_get_error(SwanRuntimeContext* context, SwanRuntimeError* output);
void swan_runtime_clear_error(SwanRuntimeContext* context);
void* swan_runtime_alloc(SwanRuntimeContext* context, uint64_t bytes);
void swan_runtime_free(SwanRuntimeContext* context, void* allocation);
int32_t swan_runtime_reserve_memory(SwanRuntimeContext* context, uint64_t bytes);
void swan_runtime_release_memory(SwanRuntimeContext* context, uint64_t bytes);
int32_t swan_runtime_has_capability(SwanRuntimeContext* context, uint64_t capability);
int32_t swan_runtime_require_capability(SwanRuntimeContext* context, uint64_t capability);
int32_t swan_runtime_enqueue(SwanRuntimeContext* context,
                             SwanRuntimeCallback callback, void* user_data);
/* Only the thread that created the context may drain its UI/host callback queue. */
uint64_t swan_runtime_drain(SwanRuntimeContext* context, uint64_t max_callbacks);
void swan_runtime_set_log_handler(SwanRuntimeContext* context,
                                  SwanRuntimeLogHandler handler, void* user_data);
void swan_runtime_set_trace_context(SwanRuntimeContext* context,
                                    uint64_t trace_id, uint64_t span_id);
void swan_runtime_log(SwanRuntimeContext* context, int32_t level, const char* message);
void swan_runtime_log_at(SwanRuntimeContext* context, int32_t level, const char* message,
                         const char* file_name, uint32_t line, uint32_t column);
uint64_t swan_runtime_now_ns(SwanRuntimeContext* context);
uint64_t swan_runtime_random_u64(SwanRuntimeContext* context);
void swan_runtime_get_metrics(SwanRuntimeContext* context, SwanRuntimeMetrics* output);

/* Bounded multi-producer/multi-consumer pointer channel. Payload ownership
 * remains with the caller; close wakes all blocked senders and receivers. */
SwanRuntimeChannel* swan_runtime_channel_create(uint64_t capacity);
void swan_runtime_channel_close(SwanRuntimeChannel* channel);
void swan_runtime_channel_destroy(SwanRuntimeChannel* channel);
int32_t swan_runtime_channel_send(SwanRuntimeContext* context,
                                  SwanRuntimeChannel* channel, void* message,
                                  uint64_t timeout_ns);
int32_t swan_runtime_channel_receive(SwanRuntimeContext* context,
                                     SwanRuntimeChannel* channel, void** message,
                                     uint64_t timeout_ns);
uint64_t swan_runtime_channel_size(SwanRuntimeChannel* channel);

/* Bounded work-stealing executor. worker_count=0 selects the detected logical
 * CPU count; background workers start lazily on the first parallel operation.
 * For one call, the submitting thread participates alongside at most
 * worker_count-1 background workers. A zero grain selects an adaptive chunk;
 * tiny adaptive ranges may execute on the submitting thread without starting
 * the worker pool. Concurrent submissions are supported. Callbacks for distinct indices may
 * run concurrently and in any order; callback user_data must therefore be
 * safe for concurrent access. Passing a context enables cancellation checks,
 * task-lifetime registration, and runtime allocation context propagation.
 * Executor destruction waits for active parallel_for calls and must not be
 * called from one of its callbacks. After destroy returns, the handle is
 * invalid and all callers must stop using it. */
SwanRuntimeExecutor* swan_runtime_executor_create(uint32_t worker_count);
uint32_t swan_runtime_executor_worker_count(const SwanRuntimeExecutor* executor);
int32_t swan_runtime_executor_parallel_for(
    SwanRuntimeExecutor* executor, SwanRuntimeContext* context,
    uint64_t begin, uint64_t end, uint64_t grain,
    SwanRuntimeParallelForCallback callback, void* user_data);
/* Returns zero when called from one of this executor's active callbacks. */
int32_t swan_runtime_executor_destroy(SwanRuntimeExecutor* executor);


#ifdef __cplusplus
}
#endif
#undef SWAN_NORETURN
