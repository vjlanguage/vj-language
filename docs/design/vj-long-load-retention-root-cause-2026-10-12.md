# Long-load retention root cause

## Status

Root-cause design decision. The evidence below is diagnostic and does not
qualify the mainstream-language performance goal.

## Evidence

The ordinary ReleaseFast VJ Blog source lane and the equivalent Node lane were
run through the normal product launcher with validated responses. These are
single-round diagnostic acquisitions, so they are not multi-round acceptance
results.

| Validated requests | VJ RSS at end | Node RSS at end | VJ throughput | Node throughput |
|---:|---:|---:|---:|---:|
| 1,000 | 115,064,832 B | 90,423,296 B | 10,690 req/s | 12,632 req/s |
| 5,000 | 202,375,168 B | 93,995,008 B | 9,379 req/s | 16,048 req/s |
| 10,000 | 313,245,696 B | 109,379,584 B | 7,816 req/s | 15,988 req/s |

The measurements were taken after the checked replacement correctness gate and
after rebuilding the VJ Blog products with the same executable identity. They
are evidence of retention and queueing behaviour, not proof that one specific
container owns every byte.

A previous experiment changed all three collection budgets from
`max_entries / 2` to a fixed low watermark of `max_entries / 16`. Under the
same 100,000-request, concurrency-64 source workload, that change produced
approximately 0.12x Node throughput, 16.68x Node p95 latency, 8.46x Node CPU
per response, and 17.57x Node RSS. The policy was reverted. This rejects
"run the existing full joint collector more often" as the repair.

## First owning-boundary intervention

The scheduler previously retained up to 128 empty `ComponentJobFrames` owners
without considering the capacity of their segmented arenas or frame metadata.
An empty job therefore kept the largest request activation it had ever seen.
The scheduler now retains at most 32 small jobs, rejects arenas over 16,384
words or metadata capacity over 256 records, and lets oversized owners die at
retirement. This is a fixed runtime ownership rule, not a benchmark selector.

The same one-round, concurrency-64 diagnostic workload was then repeated after
rebuilding the ReleaseFast product and VJ Blog artifact with the same identity:

| 10,000 validated requests | Before cache scavenging | After cache scavenging |
|---|---:|---:|
| VJ RSS at end | 313,245,696 B | 102,416,384 B |
| VJ throughput | 7,816 req/s | 11,078 req/s |
| VJ p95 latency | 14.49 ms | 9.57 ms |
| VJ CPU/response | 0.157 ms | 0.119 ms |

The paired Node control in the post-change run measured 104,955,904 B RSS,
16,170 req/s, 6.11 ms p95, and 0.071 ms CPU/response. The post-change run is
still one diagnostic round and is therefore insufficient for acceptance, but
the large RSS and throughput movement confirms that unbounded reusable arena
retention was a major contributor to the long-load gap.

## Root cause at the owning boundary

The runtime has one stop-the-world collector for heap entries, Task entries,
and environment cells. Each domain charges allocation debt, but any domain
crossing its fixed half-capacity budget invokes a full joint mark and sweep.
The design therefore has two bad states:

1. The half-capacity budget permits a large temporary population to accumulate
   before reclamation. This explains the observed RSS growth before a long run
   reaches a collection boundary.
2. Lowering the same budget makes the complete cross-domain traversal run too
   often. It stalls the single host-loop owner, increases the live request
   backlog, and raises RSS even though each individual sweep is smaller.

The remaining common defect is the collection boundary, not the C++
implementation language and not an isolated heap threshold. Reusable arena
scavenging removes one major native-retention source, but the current collector has no
young-object ownership, no bounded per-turn work, and no distinction between
short-lived request values and long-lived package/module roots.

## Mature mechanisms to adopt

- Use a V8/JVM-style young generation for request-local heap, Task, and
  environment publications. A minor collection must not traverse immutable
  package or module state.
- Use Go-style bounded per-worker arenas for temporary request construction,
  with explicit promotion when a value escapes into a Task, closure, response,
  or host capability.
- Use Rust-style ownership at the escape boundary: a request arena is released
  when its response and host effects settle; an escaped value moves to the
  session heap rather than remaining attached to the request arena.
- Keep the existing precise root maps from the LLVM-inspired liveness design,
  but make them generation-aware. A minor collection scans remembered edges
  from promoted frames, closures, Tasks, and host resources instead of every
  object in every domain.

These mechanisms are compatible with the five coordinated execution tiers:
all tiers publish through the same generation and escape contract. No tier may
retain a private cache or benchmark-only allocator.

## Selected redesign

1. Introduce an explicit request execution region owned by the scheduler turn.
   It owns short-lived heap values, Task publications, environment cells, and
   host completion records until settlement.
2. Add a promotion operation for values that cross an await, response result,
   closure capture, global/module store, or external host callback. Promotion
   moves ownership to the session generation and records a remembered edge.
3. Replace the fixed half-capacity trigger with bounded minor-collection work
   per scheduler turn. A full collection is reserved for an explicit pressure
   boundary or shutdown, never selected solely because one domain crossed a
   shared fixed fraction.
4. Make request-region release observable in diagnostic mode: region bytes,
   promoted bytes, remembered edges, minor collections, full collections, and
   peak live bytes. Diagnostic output remains opt-in and is excluded from
   performance scoring.
5. Retire the old joint-debt trigger only after request, artifact, Express, and
   VJ Blog correctness gates pass with allocation-failure, cancellation,
   closure, database, filesystem, and shutdown coverage.

## Acceptance

The redesign is accepted only if it preserves response and side-effect
equivalence and then shows, on the unchanged long balanced workload:

- no request-count-proportional RSS growth after the live working set reaches
  steady state;
- no increase in validated p95 caused by collector pauses;
- independent CPU, throughput, and memory measurements within the goal's
  Node.js thresholds;
- no stale Task, closure, host handle, or notification survives its owning
  request region.

Until those checks pass, the long-load root cause remains confirmed at the
collection-boundary design, while the exact retained object classes remain an
implementation measurement task.

## Native continuation boundary intervention

The next measured owner was the per-request dispatch and continuation path. A
native asynchronous call publishes its child frame through
`enter_admitted_fused_async_call` before returning from the native operation.
The old boundary returned `Yield`, forcing the scheduler to enqueue and later
dequeue a frame that was already ready. The boundary now returns `Continue`.
Only a real suspension returns `Await`; handoff and terminal completion keep
their existing meanings.

The opt-in cost profile confirmed the structural effect: yield actions fell
from 28,116 to 2 on a 10,000-request concurrency-64 run, while the operation
still recorded 33,347 fused async entries and completions. The profile itself
was excluded from scoring. Ten-round ordinary HTTP cohorts then measured:

| Cohort | Ready | Throughput | p95 | CPU/response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| 10,000 requests | 0.970x | 0.914x | 1.014x | 0.734x | 0.308x |
| 100,000 requests | 0.971x | 0.736x | 1.318x | 1.191x | 0.275x |

Both cohorts stayed within the initial independent thresholds and all
responses and shutdowns were valid. This confirms a root-cause fix in the
native continuation boundary, while the remaining product-level work is to
repeat the same validation for VJ Blog and the checked-artifact lane.
