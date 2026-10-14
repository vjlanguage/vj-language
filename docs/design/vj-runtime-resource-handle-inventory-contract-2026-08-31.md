# VJ Runtime externally-owned handle inventory contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted inventory for `VJ-RUNTIME-SUPERSET-P3-02` — 2026-08-31

This document is the Runtime Superset cross-layer index for externally-owned
resources. It records the current owner, acquisition surface, release surface,
and state-bearing implementation for each maintained VM/native boundary. It
does not claim that every row already has uniform move, borrow, cancellation,
or forced-shutdown semantics; those are later P3-02 children.

## Inventory

| Resource class | Current owner record | Acquire / admission | Release / shutdown | State boundary |
|---|---|---|---|---|
| File and directory handles | `VjFileObject`; `NativeFsHandleRecord` | `std.fs.open`, `std.fs.openDir`; native checked open paths register a record | `std.fs.close`; `fs_handle_cleanup_impl`; VM object destruction is leak safety | open, closed, invalid or wrong-kind |
| VM sockets | `VjSocketObject`; `NativeSocketRecord` | `std.socket.listenTcp`, `connectTcp`, `bindUdp`; `vj_socket_wrap` | `std.socket.close`; `native_socket_close_impl` | open, closed, invalid or wrong-kind |
| Native HTTP/TCP server resources | backend-owned server and connection ids | `native_net_listen_impl`, backend accept/connect paths | `native_net_server_stop_impl`, `native_net_tcp_close_impl`, backend shutdown | active, stopped/closed, invalid id |
| Child processes and channels | `VjProcessObject`; `NativeProcessRecord` | `std.process.spawn`, `spawnChannel`, `run` | `waitFor`, `close`, `terminate`, `kill`; process registry cleanup | live, reaped, closed, invalid |
| Database connection, statement, result, and pool handles | `VjDbConnection`, `VjDbStatement`, `VjDbResult`, `VjDbPool`; VM/native slot tables | `connect`, `prepare`, `query`, pool acquire | `vj_db_close`, `vj_db_statement_free`, `vj_db_result_free`, pool release/destroy; statement ownership transfers to a live result | live, transferred, released, invalid slot |
| FFI context, library, function, type, and signature objects | `FFIContext`, `FFILibrary`, `FFIFunction`, `FFIType`, `FFISignature` | FFI context creation, library open, type/signature/function construction | matching `*_free`, `ffi_library_close`, `ffi_context_destroy`; symbols are borrowed from their library | owned, borrowed symbol, closed library, invalid descriptor |
| Async futures, promises, tasks, and executors | `VjFuture`, `VjPromise`, `VjAsyncTask`, `VjAsyncExecutor`; `VjNativeTaskRecord` for native task handles | future/promise creation, executor admission, `std.task.spawn` | retain/release, promise destroy, task close, executor shutdown/destroy, native task cleanup | pending, running, settled/cancelled, closed or invalid handle |
| Event-loop callbacks | `OwnedEnqueueFn` callback plus `user_data` | next-tick/microtask enqueue | owner-thread drain or discard callback | borrowed until drain/discard; no persistent VJ resource handle |
| Compiler workers | `WorkerHandle`; compiler worker pool | worker-pool creation and job admission | pool stop, join, and destroy | admitted, stopping, joined |
| File watcher and hot-reload state | `VjFileWatcher`; `VjHotReload` | watcher/hot-reload creation and watch registration | watcher stop/destroy and hot-reload destroy | stopped, running, destroyed |
| Debug server streams and sockets | `VjDebugServer` `FILE*` streams and listen/client sockets | debug server creation/start | server destroy and socket/stream close | listening, connected, closed |

## Boundary exclusions

- `GCObject*`, request-scope allocations, and boxed VJ values are managed or
  borrowed memory, not externally-owned handles. Their root/pin rules remain
  in the GC resource-boundary contract.
- Startup images and snapshots contain no live file, socket, process, database,
  task, thread, FFI, watcher, or event-loop handles. A snapshot transfers
  relocatable data only; each external resource is recreated by its owner.
- Regex NFA states, JSON trees, and ordinary VJ arrays are heap-owned data,
  not external resources. Vendor and `third_party` implementations are outside
  this project-owned inventory.

## Evidence and next owners

The static inventory gate is
`scripts/checks/runtime/check_vj_resource_handle_inventory_contract.py`. Its
positive rows require the source owner anchors above; its negative rows reject
the excluded memory/snapshot/vendor classes from being silently treated as
resource handles.

Existing owner lanes provide runtime evidence for the shipped resource classes:
filesystem open/close, socket loopback failure, process lifecycle, task close,
database close/result release, typed collection release, and FFI cleanup each
run positive and negative VM/native or C++ boundary tests. P3-02 children still
own the uniform state machine, deterministic defer/RAII cleanup, invalid-use
diagnostics, and cross-boundary transfer proof.
