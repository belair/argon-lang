# Swan Runtime Safety and Execution Context

The runtime exposes an opt-in `SwanRuntimeContext` for each script/run. Hosts should create one context per execution, pass it to the generated-code/host adapter, and destroy it when the run ends.

## Execution and memory safety

- Register finalizers with `swan_runtime_add_cleanup`. They run exactly once in reverse registration order when the context is destroyed. A throwing finalizer cannot prevent later finalizers from running.
- `swan_runtime_alloc` / `swan_runtime_free` provide max-aligned host allocations charged by payload plus the fixed runtime allocation header against the per-run heap quota, so zero-byte allocations still consume quota; outstanding allocations are reclaimed at context destruction, and foreign or duplicate frees are rejected. `swan_runtime_reserve_memory` / `swan_runtime_release_memory` are available when a host allocator manages its own storage. Legacy reference-counted `__swan_allocate` objects are also charged to the currently bound run by payload plus their fixed object header. Their quota leases release accounting when objects are freed or detach safely during context teardown, so a surviving object can still be released afterward. A single per-context lease registry tracks only live allocations, avoiding cleanup metadata that grows with historical allocation churn. Heap-quota exhaustion and overflow-sized requests report `SWAN_RUNTIME_ERROR_MEMORY_LIMIT`; backing-allocation or registry failures report a structured host error while the task registration still protects the context. Quota metrics include fixed per-allocation headers but exclude allocator and registry bookkeeping overhead.
- Configure `max_stack_depth` and use `swan_runtime_enter_frame` / `swan_runtime_leave_frame` at generated function boundaries. The runtime reports a structured stack-limit error instead of relying on native stack exhaustion.
- The existing reference-counted allocator remains the ownership mechanism for managed objects. Context cleanup is for external resources such as file handles, sockets, subscriptions, and host registrations.

## Fault isolation and cancellation

- Errors have stable categories, source coordinates, and up to 32 call frames. Compiler-generated function frames include the originating source filename in the production LLVM backend when the compiler has file metadata. The first failure is preserved until explicitly cleared so a later cancellation poll cannot hide the root cause. A sticky atomic failure flag makes `swan_runtime_check`, safepoints, and step-budget guards stop generated execution immediately; `swan_runtime_clear_error` resets it. Use `swan_runtime_set_error`, `swan_runtime_get_error`, and `swan_runtime_clear_error` at host/runtime boundaries.
- `swan_runtime_consume_steps` enforces an instruction budget when the interpreter or generated code calls it. Configure `timeout_ns` and poll `swan_runtime_check` at cooperative safepoints.
- `swan_runtime_cancel` is thread-safe. Long-running host tasks should bracket their lifetime on the same thread with `swan_runtime_task_enter` / `swan_runtime_task_leave`; destruction cancels and waits for registered tasks and active safepoints to drain. Each `swan_runtime_safepoint` also registers its own short lifetime before touching context state, so direct safepoint calls are drained safely. Cancellation is cooperative: native code that never returns to a safepoint cannot be safely interrupted in-process.
- This context is not an OS sandbox. Untrusted native code must run in a separate process/container with OS resource and syscall restrictions.

## Concurrency and UI bridge

- Context state and the callback queue are synchronized for concurrent producers. Bounded MPMC pointer channels (`swan_runtime_channel_*`) provide blocking send/receive, optional deadlines, and close notifications for worker synchronization; message ownership remains with the caller. Long-running host workers must bracket their lifetime on the same thread with `swan_runtime_task_enter` / `swan_runtime_task_leave`; context destruction cancels and waits for registered tasks and active safepoints.
- `swan_runtime_enqueue` uses a bounded queue. It rejects excess work and records backpressure rather than growing without limit.
- Only the context-creating thread can drain callbacks through `swan_runtime_drain`. A `max_callbacks` value of zero drains only the queue batch present at call entry, deferring newly posted callbacks to the next frame so self-replenishing work cannot starve rendering. UI/host mutations should be posted through this queue and drained at the host's designated frame/event-loop boundary. Close channels and join all users before destroying them. Do not destroy a context from one of its own registered tasks, a direct safepoint/debugger hook, or from inside a callback or cleanup handler owned by that context. Self-destruction from a registered task or active safepoint/debugger hook is rejected with a structured host error before teardown begins. Teardown is single-owner and recursive/concurrent destroy attempts are ignored. The runtime registry validates handles before task registration and destruction, so concurrent and late duplicate calls are rejected while the handle address remains unregistered. A context pointer becomes invalid after destroy and must never be reused by the host; the registry is defense in depth, not a replacement for handle-lifetime discipline. Callers must also coordinate every other API call against teardown.
- Generated main contexts default to zero capabilities. A trusted host launcher can explicitly grant a comma-separated subset with `SWAN_RUNTIME_CAPABILITIES=filesystem,network,environment,process,ui`; surrounding ASCII whitespace is trimmed from each token, unknown names are ignored, and unset or empty remains default-deny. Embedded hosts should prefer passing an explicit mask to `swan_runtime_generated_main_enter_with_capabilities` or binding a configured context.
- SwanUI checks `SWAN_CAPABILITY_UI` whenever a runtime context is bound. Generated executable entry points grant only the UI capability when the compiled module explicitly imports `swanui`; embedded hosts that supply a context retain full control over its capability mask. A UI context is bound to its creating thread; tree operations and explicit destruction from other threads are rejected. Worker tasks should post UI mutations to the runtime callback queue for owner-thread draining. A UI context created during a run registers a finalizer with that run, so its view tree is released automatically after registered execution tasks drain; hosts may still destroy it explicitly. The host must stop direct UI API calls before destroying the owning runtime context.
- Callback execution is serialized on the owner thread; a zero drain limit processes only the callbacks queued at frame entry, deferring newly posted work to the next drain. Thrown host callbacks are contained and counted. Enqueueing is rejected after cancellation/deadline expiry. The runtime does not silently create worker threads or claim that arbitrary user data is thread-safe.

## Worker channels

- `swan_runtime_channel_create` creates a bounded multi-producer/multi-consumer channel for opaque message pointers.
- Send and receive wait indefinitely when `timeout_ns = 0`, or return after the supplied timeout. Supplying a runtime context makes waits cooperatively observe cancellation/deadlines.
- Closing a channel wakes blocked senders and receivers. Buffered messages remain receivable after close; once drained, receives fail.
- The channel does not own or free message payloads. Join all threads using a channel before destroying it; close first to wake waiters.

## Resource limits and capabilities

- Configure per-run instruction, reserved-heap, stack-depth, and deadline limits.
- Capabilities are default-deny. Unknown capability bits fail closed. Host adapters must call `swan_runtime_require_capability` before filesystem, network, environment, process, or UI access. The runtime does not expose these host APIs itself.
- Compiler-generated LLVM functions automatically register task lifetimes, push source-aware frames, poll safepoints, and charge instruction steps; generated managed allocations use the active run's heap quota. Swan's production compiler emits LLVM IR and native object code, not C source. Host-written native code and custom allocators must use the task, safepoint, and memory-accounting APIs explicitly.

## Observability and deterministic tests

- Metrics expose run ID, elapsed time, steps, current/peak reserved memory, callback queue depth, rejected/executed callbacks, and error count.
- Structured logging routes messages through a host callback with run, trace, and span IDs, source file/line/column, and severity. Use `swan_runtime_log_at` when a source span is available. `max_logs_per_run` optionally caps log volume; dropped messages are counted rather than blocking the execution loop.
- `swan_runtime_set_debugger_hook` observes cooperative safepoints; hooks can implement breakpoints by calling `swan_runtime_request_pause`, and hosts resume with `swan_runtime_resume`. The same safepoints support stepping when generated code calls them at instruction boundaries.
- Metrics include frame count and last/peak frame duration through `swan_runtime_record_frame`; global allocation/reference-count diagnostics remain available through `__swan_memory_stats`.
- Hosts can inject a monotonic clock and fixed random seed for deterministic tests. The runtime API is headless and does not require UI initialization.

## Compiler and host integration boundary

The production LLVM backend instruments non-external generated functions when a runtime context is bound:

- Function entry registers a task and pushes a stack frame; normal returns and
  guarded failures release both registrations.
- Each basic-block entry is a cooperative safepoint, and each emitted IR
  instruction consumes one step from the run budget.
- Return boundaries poll once more so a panic or structured error raised by a
  final nested call cannot be returned as a successful result.
- If cancellation, timeout, stack depth, or the step budget fails, generated
  functions stop at the next guard and return a zero-initialized value. A
  generated main returns status 70 on a runtime guard failure.
- Generated executable entry points create a default, unlimited context when
  the host has not already bound one. Embedded hosts can bind a configured
  context before invoking generated functions.

Generated frames retain function names and update their source filename,
line, and column before every emitted LLVM IR instruction. Structured errors snapshot those current frames, while panic errors
also record the exact panic instruction coordinates. Compiler-generated
reference-counted objects allocated through __swan_allocate are charged to
the currently bound context heap quota, including inline array element
buffers, enum payloads, and task result storage. Quota leases release when
objects are freed or detach safely during context teardown. Stack-backed locals and compiler-generated temporary storage are not charged.

A compiler-generated panic uses __swan_panic_at and records the exact
instruction line/column in SWAN_RUNTIME_ERROR_PANIC; the legacy __swan_panic
entry point remains available and records zero coordinates. Generated code
observes the sticky error at the next guard and unwinds its runtime frame/task
registrations. A panic without a bound context retains fail-fast process-abort
behavior. Process-level isolation remains an OS/container responsibility. Do
not treat cooperative in-process controls as a sandbox.

## Generated-code context binding

Host adapters bind a configured run on each execution thread with
`swan_runtime_set_current(context)`. The function returns the previous
thread-local binding, allowing nested execution to restore it afterward.
Generated functions query the binding with `swan_runtime_current()`. The
`swan_runtime_generated_enter/leave` helpers pair task and frame lifetimes;
the generated safepoint and step helpers treat a null context as an unbounded
no-op and stop when an earlier structured runtime error is already present.
The generated main-entry helpers create and destroy a default context only
when no host context is bound.
Always restore the previous binding (or bind `nullptr`) before destroying
the context. A binding on one thread is not inherited by worker threads;
each worker must bind the context independently and unbind before leaving.
Destroying a context clears the binding on the destroying thread and
generation-invalidates bindings on other threads; their next call to
swan_runtime_current() returns null without dereferencing the freed context.
Hosts must still stop all worker use before teardown and must never race
arbitrary raw-pointer API calls against destruction.
