# VJ GC and real-time product contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner:** `VJLANG-FOUNDATION-012`

## Runtime contract

VJ uses GC by default. The language does not promise Rust-style ownership or a
hard real-time pause bound. Product code gets explicit controls and
observability instead:

- normal collection is stop-the-world mark/sweep;
- incremental collection can be enabled with an object step size and optional
  microsecond time budget;
- roots, pinning, mark callbacks, finalizers, and write barriers are explicit C
  runtime boundaries;
- memory profiling reports allocations, deallocations, current/peak usage,
  GC events, sites, histograms, and timelines;
- native async values and typed collection aggregates use explicit runtime root
  ownership while they cross host or worker boundaries;
- finalizers and GC are not resource shutdown protocols; files, sockets,
  database handles, and native resources still require explicit close/stop APIs.

## Product guidance

Server, tool, and game code may use incremental collection and allocation
profiling when latency matters. A game or other hard-real-time product must
measure its own frame budget and may need an explicitly managed native subsystem
for the most latency-sensitive data. VJ currently makes no claim that any GC
configuration satisfies a universal frame or tail-latency bound.

## Verification

The current executable runtime evidence is:

```text
zig build test-gc          -> 32/32
zig build test-mem-compact -> 23/23
zig build test-mem-profile -> 23/23
```

The GC suite covers roots, reachability, finalizers, pinning, stress mode,
heap limits, incremental phases, incremental timing configuration, and stats.
Its foundation workload measures peak heap, incremental time, last collection
time, closure-shaped child retention, pinned native-handle retention, and full
release back to an empty heap. The current run recorded `peak=75480` bytes,
`incremental_us=16`, `live=3`, and `last_gc_us=15` on this host; these are
observations, not portable guarantees. Compaction and profiling suites cover
incremental pause statistics and the allocation/GC observability surface.
These tests establish behavior and instrumentation; they do not become a
false hard-real-time claim.
