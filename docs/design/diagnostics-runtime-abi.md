# VJ Internal Diagnostics Runtime ABI

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This document defines ABI version 6 between `libvj_core` and optional
debugger and profiler backends. It is an internal packaged interface, not an
extension to VJ's public SDK ABI under `include/vj/`.

The ABI does not permit a backend to create a VM, invoke parsing, semantic
analysis, IR construction, bytecode generation, garbage collection, or object
allocation. `libvj_core` remains the only owner of all of those operations.

## Version negotiation

`vj_diagnostics_core_get_api(requiredVersion)` returns a function table only
when `requiredVersion` exactly equals `VJ_DIAGNOSTICS_ABI_VERSION`. A backend
with any other version must fail closed. Every fixed-layout input begins with
`struct_size`; core accepts a larger future layout but reads only the v3
prefix. Function-table `struct_size` and `abi_version` must both be validated
before use.

## Ownership

- `VjDiagnosticsSession` is opaque. Core allocates, owns, and destroys it only
  through `close_session`.
- Session snapshots and requests are caller-owned fixed-layout values. They
  contain no VM, AST, bytecode, STL, C++ object, or allocator-owned payload.
- Metadata snapshots contain only copied fixed-layout records and immutable
  UTF-8 text. Core allocates them, a backend reads them, and the backend calls
  `release_metadata`; it never frees individual pointers or retains text after
  that call.
- Event messages are core-owned immutable bytes valid only during the event
  callback. A backend that needs persistence must copy them into its own
  storage before returning.
- There is no cross-boundary `malloc`, `new`, `free`, or `delete` operation.

## Lifecycle

```text
ACTIVE -- cancel --> CANCELLED -- close --> destroyed
ACTIVE -------------------------- close --> destroyed
```

Each state transition increments `generation`. A stale snapshot is detected by
comparing its generation with a newer snapshot. Closing is final and releases
the opaque handle; callers must discard it immediately. The ACTIVE session is
bound to a core-owned VM/debugger lifecycle without exposing that
lifecycle through this ABI.

## Threading and re-entrancy

The core serializes each session. An event callback is invoked without the
core mutex, but any API operation on that same session while the callback is
active returns `VJ_DIAGNOSTICS_REENTRANT`. This prevents callback code from
observing half-applied state, recursively cancelling a session, or destroying
the handle being delivered. Cross-session calls remain independent.

## Event delivery and backpressure

Event callbacks return `VJ_DIAGNOSTICS_OK` only after accepting the event. Any
other callback result is surfaced to the control caller as
`VJ_DIAGNOSTICS_BACKPRESSURE`. Core state remains queryable through an
immutable snapshot, so a backend can reconcile terminal state without relying
on a retry of an event it rejected. The bounded asynchronous queue and
delivery watermark needed for non-terminal runtime events are explicitly
deferred to `DBP-003`.

## Control and failure rules

An unbound session implements `CANCEL` as a terminal lifecycle transition and
rejects pause, resume, and step requests with `VJ_DIAGNOSTICS_UNSUPPORTED`.
For a live debug runtime, the core-owned session drives pause, resume,
step-over, step-in, step-out, and cancellation without exposing a VM or
debugger pointer. A failed control hook leaves the lifecycle state unchanged;
this is an explicit failure, never a no-op or fake success result. Invalid
layouts return `VJ_DIAGNOSTICS_INVALID_ARGUMENT`; closed sessions return
`VJ_DIAGNOSTICS_INVALID_STATE`; repeat cancellation returns
`VJ_DIAGNOSTICS_CANCELLED`.

## Immutable diagnostic metadata

`capture_metadata` accepts a fixed-layout request for stack frames, locals, or
globals. Core creates a point-in-time immutable snapshot containing stable
FNV-1a source/module identities, source paths, module and symbol names,
bytecode offsets, source lines, variable scope/slot flags, type names, and
formatted value text. The result contains no VM, debugger, parser, semantic,
IR, bytecode, GC, or allocator handle. `release_metadata` is the only valid
way to release it. A session without a core metadata producer returns
`VJ_DIAGNOSTICS_UNSUPPORTED`; cancelled and closed sessions fail explicitly.

## Profiler event boundary

`set_profile_event_sink` installs one fixed-layout process-local sink for the
matching core package. Core assigns every profiler facade an opaque numeric
source ID and emits only minimal facts: scope entry/exit, allocation/free, and
GC start/end. An event contains timestamp, duration, byte count, flags, and
callback-duration name text; it never contains a profiler struct, allocation
address, VM value, VM pointer, or ownership-bearing object. Clearing the sink
turns delivery off synchronously. When no sink is registered, producers take
only one atomic enabled check and do not allocate source IDs or invoke a
callback.

The existing public `VJProfiler` and `VjMemProfiler` report APIs remain
ABI-compatible facades. Their public in-memory layouts remain core-owned for
binary compatibility. For the product command, core copies completed aggregate
records into an immutable `VjDiagnosticsProfileSnapshot`; the package-relative
profiler backend receives only that fixed-layout snapshot and renders sorted
text, CSV, JSON, or flamegraph output through a core-owned byte sink. The
backend neither receives a `VJProfiler`, VM, allocation address, `FILE*`, nor
any allocator-owned object. This provides a real `vj profile` product path
without inventing an empty module or breaking existing C callers.

## Backend loading and unload

This ABI defines no loader fallback. The debug and profiler backends load only
from their package-relative paths, after manifest hash and exact ABI
verification. A backend may
be unloaded only after core has closed all sessions and stopped event delivery;
normal `vj run` must not load either backend.

`get_hot_reload` returns a borrowed, opaque `VjHotReload` observation handle
only after the core-owned session has started and enabled hot reload. It does
not transfer ownership: core destroys the handle during session teardown and
the backend must neither retain it after close nor destroy it. The entry exists
solely to preserve the public debug-server C ABI; protocol requests continue
to use fixed-layout diagnostics messages.

## Verification

`zig build test-diagnostics-abi` verifies exact ABI negotiation, public
fixed-layout assertions, session creation and snapshotting, immutable metadata
capture and release, cancellation,
terminal-state behavior, callback delivery, rejection of same-session callback
re-entrancy, unsupported execution controls, and deterministic close. The
test links the real dynamic `libvj_core`; its negotiated interface has no VM,
parser, semantic, IR, bytecode, GC, AST, STL, allocator, or C++ object type.

`zig build` links the same implementation into `libvj_core`; the host core
exports `vj_diagnostics_core_get_api`, verified with
`nm -gU $VJ_ARTIFACT_ROOT/lib/libvj_core.dylib`. This ensures the contract tested above
is the contract that a future package-relative backend will negotiate with.

Focused profiler tests additionally verify time-profiler scope/allocation/free
events and memory-profiler allocation/free/GC events, stable opaque source IDs,
and zero callback delivery after the sink is cleared.
