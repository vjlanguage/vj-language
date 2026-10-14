# Trace function identity ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implementation and acceptance in progress; no performance gain claimed.

The ordinary callback-return fixture fails in the retained old and current trace
products. Source inspection finds two violated boundaries: a compiled subset
renumbers function references, then publishes its private index as a callable
value; the typed interpreter accepts a synchronous strategy result and copies
its payload without the existing execution-value decoder.

Program function identities belong to the checked program, not a compiled subset.
The trace owner will copy an explicit one-to-one local-index-to-program-identity
table at compilation and own its reverse lookup. Direct code edges retain local
indices; FunctionId values, arguments, host boundaries, and returned values use
program identities. Indirect code dispatch resolves a program identity through
that owned table and rejects missing identities. Standalone compilation uses the
identity mapping. Duplicate identities, size mismatches, and null mapped tables
must fail construction before publication. Input tables may be destroyed after
compilation; the owner must not borrow them.

Typed synchronous strategy results will use the same execution-value decoder as
other public values, preserving closure validation and canonical function tags.
This does not introduce a fallback for malformed results or alter static checking.

Rust's distinction between DefId and owner-local HirId illustrates why a local
code index cannot replace a definition identity; VJ adapts the ownership principle,
without changing its implementation language. [Official HIR identifiers](https://rustc-dev-guide.rust-lang.org/hir.html#identifiers-in-the-hir).

Acceptance includes nonidentity/reordered trace tables, returned and parameter
callables, invalid mappings, the ordinary imported callback fixture, existing
trace/typed tests, and current ordinary application response validation. All five
strategies must continue to build and their stage results must remain separately
reported. A correctness fix alone is not a runtime speedup.

## Callable ownership boundary

Opaque closure payloads retain their owner/generation bits during argument,
host-result, and return transport. The trace product eligibility check rejects
indirect calls and closure construction throughout its compiled call graph;
those operations remain owned by the typed interpreter. Transport does not
invoke a closure or validate its capture frame. The typed public-value decoder
validates returned closures against the live owner table.

## Verified correctness checkpoint

The fresh trace ReleaseFast product passes the ordinary imported callback
fixture (77), closure transport fixture (15), two-hop import (42), and alias
shadowing (42). A fresh Debug build with assertions enabled passes all 34 CTests,
including reordered identities and opaque closure round-trip tests. These are
correctness results; current performance and other-strategy acceptance remain
pending. Raw product evidence is in
[the correctness record](../plan/evidence/cpp-trace-function-identity-correctness-2026-10-01.json).

The CMake test build uses the installed Xcode compiler and SDK with LLVM 18
libraries. LLVM dependency imports formerly exposed the SDK C-header root as an
explicit system include ahead of libc++ wrappers. CMake now leaves SDK root
resolution to the compiler, retaining dependency-specific include directories.
LLVM 18's bundled libc++ also failed on INFINITY against the current SDK;
validation therefore uses the matched Xcode C++ standard library instead of
patching third-party headers. This does not change the guarded product build.

## Final scoped acceptance

All five guarded ReleaseFast product builds completed. Four ordinary product
fixtures per strategy passed (20/20), including imported function returns and
captured closure transport. See
[all-strategy correctness](../plan/evidence/cpp-trace-function-identity-five-correctness-2026-10-01.json).

The revised trace product completed ten alternating VJ/Node pairs on the fixed
19-path populated public-read workload, concurrency 16, 10,000 validated
responses per process per pair (200,000 responses). All pairs qualified for the
ordinary cold source path and response status/body/header contract.

| Metric | VJ median | Node median | Paired VJ/Node median | Gate |
| --- | ---: | ---: | ---: | --- |
| timeToReadyMs | 105.280271 | 63.327125 | 1.660 | Pass |
| timeToAllPathsReadyMs | 115.729479 | 71.089729 | 1.627 | Pass |
| throughputRequestsPerSecond | 5764.097661 | 15302.187334 | 0.375 | Fail |
| latencyP95Ms | 5.442979 | 1.783291 | 3.068 | Fail |
| cpuMsPerValidatedResponse | 0.205500 | 0.074000 | 2.803 | Fail |
| rssBytesAtEnd | 106586112.000000 | 97198080.000000 | 1.096 | Pass |

This is a correctness repair with no claimed performance gain. Startup passes
this workload's initial gate; trace throughput, CPU cost, and p95 still fail.
The raw record includes all observations, spread, and 95% bootstrap intervals:
[trace ordinary benchmark](../plan/evidence/cpp-trace-function-identity-public-read-c16-10000-2026-10-01.json).
The earlier five-strategy scores are prior binary measurements, not fresh
performance conclusions for the rebuilt four other strategies. Full application
coverage, graceful shutdown, and warm artifact startup remain unaccepted.

## Subsequent all-strategy acceptance

The four other rebuilt products have now completed fresh ten-pair timing runs.
The earlier pending-performance statement above is superseded by
[the complete five-strategy stage result](vj-cpp-function-identity-five-strategy-result-2026-10-01.md).
The recorded trace metrics remain the same retained trace sweep.
