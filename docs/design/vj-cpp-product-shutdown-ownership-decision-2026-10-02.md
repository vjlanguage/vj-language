# C++ Product Shutdown Ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: transport/service drain and POSIX standalone signal ownership implemented. All five ReleaseFast strategies pass the scoped pending-handler lifecycle cases and ordinary public-read comparison with normal exit. Complete lifecycle acceptance remains incomplete.

## Historical five-strategy behavior

The retained checked-identifier-owner binaries were run through ordinary `vj run vjblog/api.vj` for each of the five C++ build flags. Each VJ and Node process completed 30 validated public-read responses before SIGTERM. All five C++ processes terminated with signal SIGTERM and no exit code; all five Node processes exited normally with code 0. Neither side required forced termination. These short runs verify shutdown behavior only and are not performance comparisons or full application parity.

[Raw audit and compiler identities](../plan/evidence/cpp-lifecycle-audit-audit.json). The reproduction helper and complete per-strategy output are preserved under `docs/plan/evidence/cpp-lifecycle-audit-*`.

## Owning root cause

VJBlog already awaits the HTTP service and then awaits database close before returning 0 (`vjblog/api.vj`). The C++ product does not translate process termination into service lifecycle work. Default operating-system termination therefore bypasses that source continuation and runtime destructors. The Node comparison explicitly registers signal callbacks, stops its server, and closes the database.

A second boundary prevents a simple handler fix: `HttpService::close` immediately settles the service Task, while `HttpTransport::close` queues closure of the entire application and all connections. That operation is an abort operation, not proof that admitted requests and buffered responses have completed. Merely calling it on SIGTERM could report successful cleanup while discarding work.

## Selected lifecycle design

Use one owner-thread lifecycle coordinator with Running, Draining, Closed, and Failed states. Process-signal delivery only publishes a shutdown request through a native wakeup; it must never allocate, lock, execute VJ, or destroy sockets in a signal handler. Signal registration belongs to the standalone product command, with explicit restoration; embedding must not silently replace a host application's signal policy.

On the owner thread, shutdown closes the listening socket to stop admission. Previously admitted requests retain their dispatch Tasks, value roots, database operations, and response buffers. Idle keepalive connections may close; active connections remain until their responses finish or clients abort. No new request on an existing keepalive connection may enter application dispatch after draining begins. The transport reports authoritative drain completion to the HTTP service.

The HTTP service settles its serve Task only after admitted requests and pending output have retired. The ordinary source continuation then runs database close and returns. Scheduler, services, native loop, and values are destroyed in their existing ownership order. Failures reject the Task and produce a nonzero product result. Repeated shutdown requests are idempotent. Forced termination remains separately observable and is never represented as a graceful exit.

Keep failure/abort shutdown separate from graceful drain. Do not rename the existing whole-application close operation and assume it gained drain semantics. No route-specific or benchmark-only handler is permitted.

## Implementation order and gates

1. Define transport admission and drain completion, with owner-thread state and connection retirement invariants.
2. Connect dispatch-task retirement and buffered-output completion to service Task settlement.
3. Introduce standalone process signal ownership and a native loop wakeup mechanism on supported platforms.
4. Verify idle shutdown, in-flight async database requests, backpressured large responses, client abort, repeated signals, cleanup failure, and port release. Confirm database close executes before normal process exit.
5. Rebuild all five C++ flags and run the same ordinary-command lifecycle cases. Repeat equivalent performance measurements after the lifecycle contract matches; do not transfer old scores automatically.

This is a correctness prerequisite for complete acceptance, not an estimate of startup or throughput improvement. Rust and Cargo remain outside scope. Direct checked-CFG generation is now implemented. Warm-artifact acceptance remains a separate incomplete requirement.

## Current implementation and scoped verification

`ProcessShutdown` owns standalone SIGINT/SIGTERM registration on POSIX. The ordinary CLI opts in; embedding defaults to no signal interception. Windows CLI does not opt in and graceful console termination remains unimplemented. The signal handler preserves errno and uses lock-free atomic operations plus a nonblocking pipe write. A normal thread blocks on the pipe and wakes HostLoop. The owner thread applies an idempotent HTTP drain after the listener exists; requests delivered before listen remain latched. Pipe saturation coalesces requests. Teardown withdraws the signal descriptor, restores handlers, waits for handler readers, wakes and joins the notification thread, removes the loop watcher, closes descriptors, and finally releases process ownership.

The handler follows the [POSIX async-signal-safe function constraints](https://man7.org/linux/man-pages/man7/signal-safety.7.html). Native macOS loop wakeup uses kevent internally; it is called only from the normal notification thread. The implementation uses no periodic wakeup timer. Notification failure enters the existing failure shutdown path instead of reporting graceful completion.

The final typed-slot Debug binary completed two ordinary-source application runs: SIGTERM and SIGINT, each with concurrency 16 and 3,000 validated responses on health, posts and metadata. Both VJ and Node exited normally with code 0, no terminating signal and no forced kill. Harness-observed shutdown durations were 27.24/27.29 ms for SIGTERM and 28.30/27.11 ms for SIGINT (VJ/Node). These short Debug observations are lifecycle smoke results, not performance estimates. The signal was delivered after load completion; these runs do not prove drain under actively outstanding requests or source-level database close independently of process exit.

- [Final binary identity and lifecycle results](../plan/evidence/cpp-direct-source-signal-shutdown-result-2026-10-02.json)
- [Reproduction script](../plan/evidence/cpp-direct-source-signal-shutdown-run-2026-10-02.py)

At this initial smoke stage, outstanding checks included delivery during pending work and buffered output, abort and repeated signals, source database cleanup and port release, failure cases, pre-listen delivery and all-five ReleaseFast validation. The next section records subsequent checks and their limits. Previous performance scores belong to binaries without this signal owner and are not current-version acceptance evidence.

## Additional lifecycle acceptance

The focused CMake Debug host-loop and HTTP-transport tests pass. Signal ownership tests send 20,000 SIGTERM requests and then 20,000 SIGINT requests before running the loop, verify owner-thread delivery, reject duplicate owners, and check restoration of handler pointers, flags and masks. This is a burst/coalescing test; it does not prove pipe saturation because the reader drains concurrently. The transport test sends repeated SIGTERM while an admitted 8 MiB response is buffered and verifies the complete body and authoritative drain completion. These component tests do not establish all product lifecycle behavior.

The ordinary typed-slot Debug command also passes `tests/integration/test_cpp_signal_database_drain.py`. Its source fixture admits a handler, publishes an admission marker, awaits a recursive SQLite query with a checked result, and returns a response. The test sends SIGTERM twice while the handler is pending. The connected case receives the complete 200/query-complete response; the abort case disconnects before signaling. Both exit 0, execute a filesystem marker after `await db.close`, and release the listener port. The fixture is a correctness test, not a performance workload or a production shortcut.

The marker precedes query submission. It establishes admitted handler work but does not independently prove that native SQLite execution had begun when the signal arrived. The source marker after awaited database close proves that the source cleanup continuation resumed successfully; it is not independent instrumentation of each native connection. Product pre-listen delivery, native-query-start synchronization, cleanup failure and five-strategy ReleaseFast acceptance remain open.

Subsequent ReleaseFast verification completed these same ordinary-command pending-handler cases for all five explicit C++ build flags. Each flag also completed ten paired public-read VJ/Node rounds, with normal exit required for all measured processes. The previously open all-five scoped check is now satisfied; broader lifecycle cases remain open. See [the current five-strategy results](vj-cpp-signal-owner-five-result-2026-10-02.md).

[Ordinary-command raw results and compiler/fixture identities](../plan/evidence/cpp-signal-database-drain-debug-2026-10-02.json).

Reproduction:

```sh
cmake --build zig-out/performance/cpp-contiguous-activation-2026-10-02/unit --target vj_cpp_host_loop_test vj_cpp_http_transport_test -j 2
ctest --test-dir zig-out/performance/cpp-contiguous-activation-2026-10-02/unit --output-on-failure -R '^cpp-(host-loop|http-transport)$'
VJ_ARTIFACT_ROOT=/absolute/path/to/the/tested/artifact python3 tests/integration/test_cpp_signal_database_drain.py
```
