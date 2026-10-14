# VJ Runtime externally-owned handle cleanup contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This contract records the deterministic cleanup owner for the maintained
native transport socket registry. It is one implementation slice of
P3-02's broader `defer`/RAII cleanup requirement; it does not claim that all
resource classes have been closed.

## Native socket registry

`native_socket_register` registers the native runtime shutdown hook before the
new `NativeSocketRecord` enters the registry. `native_socket_cleanup_impl` is
the registry owner for abandoned TCP listener, TCP connection, and UDP
records:

1. It takes the socket-registry mutex.
2. It closes every still-live OS descriptor through the same release helper as
   explicit `socket.close`.
3. It deletes every record and clears the registry.
4. It is idempotent; a second cleanup has no records to release.

The registry mutex and container are process-lifetime owners allocated for the
cleanup registry. They intentionally outlive C++ static destruction because
the aggregate runtime cleanup is an `atexit` owner; cleanup must never lock or
iterate already-destroyed function-local static storage.

After runtime cleanup, an old token is invalid rather than a closed identity:
kind predicates and `localPort` reject it, and `socket.close` does not release
it a second time. A newly acquired listener can bind the released port.

This preserves the existing explicit-close contract while making process
shutdown deterministic for handles abandoned by the owning VJ frame. It does
not add a global release API, reopen a closed token, or infer ownership for a
different resource class.

## Required evidence

The focused native ABI test covers an unclosed listener, runtime cleanup,
stale-token rejection, port rebinding, explicit close of the rebound listener,
and repeated runtime cleanup. The maintained `std.socket` loopback and
failure fixtures continue to run through source-backed VM and separately built
native executables.

The remaining P3-02 cleanup work covers filesystem, process, database, FFI,
task, worker, watcher, and debug-server owners separately.
