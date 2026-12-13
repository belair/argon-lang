# Swan Runtime Safety and Execution Context

The runtime exposes an opt-in `SwanRuntimeContext` for each script/run. Hosts should create one context per execution, pass it to the generated-code/host adapter, and destroy it when the run ends.

## Execution and memory safety

- Register finalizers with `swan_runtime_add_cleanup`. They run exactly once in reverse registration order when the context is destroyed. A throwing finalizer cannot prevent later finalizers from running.
- `swan_runtime_alloc` / `swan_runtime_free` provide max-aligned host allocations charged by requested payload size against the per-run heap quota (allocator/header/container overhead is not included); outstanding allocations are reclaimed at context destruction, and foreign or duplicate frees are rejected. `swan_runtime_reserve_memory` / `swan_runtime_release_memory` are available when a host allocator manages its own storage. Legacy `__swan_allocate` allocations remain tracked by global memory statistics and are not automatically charged to a context yet; generated-code integration remains follow-up work.
- Configure `max_stack_depth` and use `swan_runtime_enter_frame` / `swan_runtime_leave_frame` at generated function boundaries. The runtime reports a structured stack-limit error instead of relying on native stack exhaustion.
- The existing reference-counted allocator remains the ownership mechanism for managed objects. Context cleanup is for external resources such as file handles, sockets, subscriptions, and host registrations.

## Fault isolation and cancellation

- Errors have stable categories, source coordinates, and up to 32 call frames. The first failure is preserved until explicitly cleared so a later cancellation poll cannot hide the root cause. Use `swan_runtime_set_error`, `swan_runtime_get_error`, and `swan_runtime_clear_error` at host/runtime boundaries.
- `swan_runtime_consume_steps` enforces an instruction budget when the interpreter or generated code calls it. Configure `timeout_ns` and poll `swan_runtime_check` at cooperative safepoints.
- `swan_runtime_cancel` is thread-safe. Long-running host tasks should bracket their lifetime with `swan_runtime_task_enter` / `swan_runtime_task_leave`; destruction cancels and waits for registered tasks and active safepoints to drain. Cancellation is cooperative: native code that never returns to a safepoint cannot be safely interrupted in-process.
- This context is not an OS sandbox. Untrusted native code must run in a separate process/container with OS resource and syscall restrictions.

## Concurrency and UI bridge

- Context state and the callback queue are synchronized for concurrent producers. Bounded MPMC pointer channels (`swan_runtime_channel_*`) provide blocking send/receive, optional deadlines, and close notifications for worker synchronization; message ownership remains with the caller. Long-running host workers must bracket their lifetime with `swan_runtime_task_enter` / `swan_runtime_task_leave`; context destruction cancels and waits for registered tasks and active safepoints.
- `swan_runtime_enqueue` uses a bounded queue. It rejects excess work and records backpressure rather than growing without limit.
- Only the context-creating thread can drain callbacks through `swan_runtime_drain`. A `max_callbacks` value of zero drains only the queue batch present at call entry, deferring newly posted callbacks to the next frame so self-replenishing work cannot starve rendering. UI/host mutations should be posted through this queue and drained at the host's designated frame/event-loop boundary. Close channels and join all users before destroying them. Do not destroy a context from one of its own registered tasks or from inside a callback currently being drained/logged by that context.
- Callback execution is serialized on the owner thread; a zero drain limit processes only the callbacks queued at frame entry, deferring newly posted work to the next drain. Thrown host callbacks are contained and counted. Enqueueing is rejected after cancellation/deadline expiry. The runtime does not silently create worker threads or claim that arbitrary user data is thread-safe.

## Worker channels

- `swan_runtime_channel_create` creates a bounded multi-producer/multi-consumer channel for opaque message pointers.
- Send and receive wait indefinitely when `timeout_ns = 0`, or return after the supplied timeout. Supplying a runtime context makes waits cooperatively observe cancellation/deadlines.
- Closing a channel wakes blocked senders and receivers. Buffered messages remain receivable after close; once drained, receives fail.
- The channel does not own or free message payloads. Join all threads using a channel before destroying it; close first to wake waiters.

## Resource limits and capabilities

- Configure per-run instruction, reserved-heap, stack-depth, and deadline limits.
- Capabilities are default-deny. Host adapters must call `swan_runtime_require_capability` before filesystem, network, environment, process, or UI access. The runtime does not expose these host APIs itself.
- Memory accounting and instruction budgets become enforceable only where allocation and execution paths are instrumented to call the context APIs.

## Observability and deterministic tests

- Metrics expose run ID, elapsed time, steps, current/peak reserved memory, callback queue depth, rejected/executed callbacks, and error count.
- Structured logging routes messages through a host callback with run, trace, and span IDs, source file/line/column, and severity. Use `swan_runtime_log_at` when a source span is available. `max_logs_per_run` optionally caps log volume; dropped messages are counted rather than blocking the execution loop.
- `swan_runtime_set_debugger_hook` observes cooperative safepoints; hooks can implement breakpoints by calling `swan_runtime_request_pause`, and hosts resume with `swan_runtime_resume`. The same safepoints support stepping when generated code calls them at instruction boundaries.
- Metrics include frame count and last/peak frame duration through `swan_runtime_record_frame`; global allocation/reference-count diagnostics remain available through `__swan_memory_stats`.
- Hosts can inject a monotonic clock and fixed random seed for deterministic tests. The runtime API is headless and does not require UI initialization.

## Current integration boundary

This change provides the runtime primitives and their unit tests. Automatic compiler instrumentation (inserting safepoints, stack-frame entry/exit, and per-allocation quota charging), automatic capture of source spans from every generated call, and process-level sandboxing remain follow-up integration work. Do not treat an uninstrumented program as constrained merely because it has a context.


## Generated-code context binding

Host adapters can bind the active run on each execution thread with
`swan_runtime_set_current(context)`. The function returns the previous
thread-local binding, allowing nested execution to restore it afterward.
Generated-code adapters can query it with `swan_runtime_current()`.
Always restore the previous binding (or bind `nullptr`) before destroying
the context. A binding on one thread is not inherited by worker threads;
each worker must bind the context independently and unbind before leaving.
Destroying a context clears the binding only on the thread performing
destruction; hosts must coordinate and unbind other workers before teardown.
