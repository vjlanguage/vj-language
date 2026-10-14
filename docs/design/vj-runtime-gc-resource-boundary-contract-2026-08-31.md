# VJ GC, allocation-region, pinning, and external-resource boundary contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the current VM and native runtime surfaces —
2026-08-31

This document closes the GC/resource-boundary definition task in
`VJ-RUNTIME-SUPERSET-P0-03`. It freezes ownership semantics; it does not
claim that a GC configuration is hard real-time or that finalization replaces
resource cleanup.

## Boundary map

| Value or state | Owner | Crossing rule | End of lifetime |
|---|---|---|---|
| Ordinary VM object allocated by `gc_alloc` | VM/GC | Raw `GCObject*` is borrowed. Register its mutable pointer as a root before it is stored across a possible safepoint. | Reachability collection or `gc_destroy` |
| C/C++ GC collector | `GcGuard` or runtime shell | Move-only. VM and GC components obtained from a runtime are borrowed views; they are not independently destroyed. | The owning runtime/guard destroys the collector |
| Native HTTP request aggregate | Current request scope | Arrays, dynamic objects, and boxed objects are request-local until an actual store/return/root escape is observed. | Request end destroys/recycles non-escaping values; escaping values are promoted to the process registry |
| Stable native address needed outside GC-managed code | Caller during the narrow operation | Root first when the pointer may survive a safepoint. Pin only when an external API requires address stability, and pair exactly one `gc_unpin` with that operation. | Unpin before the borrowed pointer expires |
| File, socket, process, database, task, or other external handle | Opener/explicit resource owner | Handle is move-only or opaque; use the matching `close`, `free`, `wait`, or `shutdown` operation. Do not store a raw OS/library pointer in a VJ integer. | Explicit release; teardown/GC cleanup is leak safety, not the product close protocol |
| Startup-image state | Fresh process VM | Images contain relocatable serialized state only. They contain no GC addresses, pins, request frames, listeners, credentials, or live external handles. | Recreated in the fresh VM/process according to its owner |

## GC and pinning rules

1. `gc_alloc` returns a GC-managed object and therefore a borrowed pointer;
   allocation does not transfer independent ownership to the caller.
2. A local `GCObject*` that must survive collection is registered through
   `gc_push_root`/`gc_pop_root` or `gc_add_root`/`gc_remove_root`. A root stores
   the mutable pointer location, not a copied address that the collector cannot
   update.
3. Pinning through `gc_pin`/`gc_unpin` is an address-stability escape hatch, not a general retention API.
   The caller must already own the surrounding root/lifetime proof, must keep
   the pin duration bounded, and must unpin before releasing the external
   operation. A pinned object that is never unpinned is a leak-shaped retention
   defect even though the collector remains memory-safe.
4. Finalizers may release leak-safety state for an unreachable object, but
   finalizer timing is not observable application control flow and is not the
   normal close path for files, sockets, database handles, tasks, or processes.
5. Incremental marking requires the existing write barrier for a black-to-white
   reference write. The boundary is the GC API; product code must not infer
   safety from an allocation or pin flag alone.

## Allocation-region rules

The current runtime has two distinct meanings that must not be conflated:

- The VM GC allocation list is process/VM owned and is governed by roots,
  reachability, collection, and collector destruction. It is not a request
  arena and it does not promise bulk reset.
- Native HTTP request allocation scope is a thread-local, nested scope around
  a real request dispatch. It tracks request-created dynamic arrays, dynamic
  objects, and boxed objects. At scope end, non-escaping values are destroyed
  or returned to the bounded per-thread reuse pool. Values with a registered
  returned root or stored/global escape are promoted before request storage is
  released. The scope must never recycle an escaped value.

The native request scope is not a public VJ lifetime annotation and is not a
second VM GC. A value crosses it only through the runtime's retain/promote
boundary; a raw request-frame address or borrowed field view must not be kept
after request end.

## External-resource rules

External resources are not GC objects merely because a VJ value refers to
them. The opener owns the close decision. `defer`, explicit `close`/`free`,
`wait`, and `shutdown` are the product cleanup paths; cancellation and GC do
not guess whether a resource is safe to close. A finalizer or process teardown
may be a last-resort abandoned-resource sweep only when its domain contract
explicitly provides one, and must remain observable as leak safety rather than
successful application cleanup.

## Positive and negative evidence

The focused gate is
`scripts/checks/runtime/check_vj_gc_resource_boundaries.py`. It requires the
ownership/GC/request-scope implementation anchors, runs the GC C++ suite,
executes a GC workload in both VM and native lanes, executes a resource
fixture in both lanes (including rejected non-handle/double-close operations),
and runs the real native HTTP request fixture. The gate checks both the
escaping promotion result and the non-escaping cleanup result; it does not
convert those observations into a universal latency or memory guarantee. The
larger `test-native-runtime-strings` aggregate remains a separate suite: on
this host its existing async future test did not terminate, so it is not used
as evidence for this boundary.
