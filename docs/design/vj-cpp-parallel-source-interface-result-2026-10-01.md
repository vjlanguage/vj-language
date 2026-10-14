# C++ Parallel Source-Interface Promotion Experiment

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status: rejected as a product optimization.** The experiment preserved full
semantic analysis and ordinary `vj run`, but four workers did not produce a
measurable end-to-end startup gain. The parallel promotion code was removed.

## Question

The prior source-interface profile attributed about 45 ms to semantic promotion
within a roughly 63 ms phase. This experiment tested whether independent
dependency layers could promote concurrently without changing language
semantics or skipping checks.

## Design considered

The complete module graph was loaded before promotion. A Kahn dependency order
can be divided into layers whose modules have no dependency edges between one
another. A worker-local read-only module-loader view could resolve already
loaded dependencies while each worker mutates one module. The shared module
cache has no synchronization, so workers could not publish or load modules;
the design depended on an immutable cache during each promotion layer.

This design passed an ordinary VJBlog route probe with four workers, but was
not retained because the end-to-end measurements did not establish a useful
gain.

## Measurements

Both sweeps used the same ReleaseFast `cpp-native-baseline` artifact, ordinary
cold-source `vj run vjblog/api.vj`, one request concurrency, 30 validated
responses per round, ten VJ/Node pairs, and the same populated response
fixture. Every pair passed response-body, status, and relevant header
validation. The worker-count sweeps were separate runs rather than interleaved
against each other, so their difference is diagnostic and not a qualified
paired estimate.

| Source-interface workers | VJ ready median | 95% bootstrap interval | VJ / Node ready | VJ throughput median | VJ / Node throughput |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 763.46 ms | 757.86–768.43 ms | 12.680x | 2,862 req/s | 0.655x |
| 4 | 760.38 ms | 755.10–766.55 ms | 12.681x | 2,920 req/s | 0.678x |

The ready-time intervals overlap substantially. Throughput intervals also
overlap. The four-worker route probe returned the expected status, JSON
content type, `nosniff` header, and body hashes for `/health`, `/api/posts`,
and `/api/metadata`. Per-response CPU sampling rounded to zero or one third of
a millisecond and cannot resolve this small difference.

Raw measurements: [one worker](../plan/evidence/cpp-vjblog-native-interface-workers1-releasefast-node-paired-2026-10-01.json)
and [four workers](../plan/evidence/cpp-vjblog-native-interface-workers4-releasefast-node-paired-2026-10-01.json).

## Decision

Do not keep the parallel promotion implementation. The experiment does not
show that semantic promotion is the dominant end-to-end startup cost: removing
its serial dependency ordering did not materially move readiness time. The
previous phase profile is a cost attribution within its own instrumented
revision, not proof that this work owns the current cold-start gap. Continue
profiling the ordinary startup path and identify the phase that accounts for
the unexplained time before changing the pipeline again.
