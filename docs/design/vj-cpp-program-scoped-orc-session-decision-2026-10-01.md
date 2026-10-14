# C++ Program-Scoped ORC Session and Function Deduplication

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status: implemented; startup improved, target still missed.** This tests
program-scoped ORC ownership and de-duplicated function bodies in the C++
native baseline. It does not modify Rust or change the other four strategy
implementations.

## Evidence and hypothesis

The shared-closure experiment reduced traced backend compile events from 33 to
24, while aggregate traced compile duration remained approximately 730 ms.
The uninstrumented ten-pair source-lane benchmark measured 748 ms median to
first readiness and 12.28x Node. Code inspection showed that each
`CompiledProgram::compile` created a new `orc::LLJIT`, including when compiling
multiple subsets belonging to the same checked program.

Moving LLJIT ownership to the native baseline's `StrategyCallExecutor` reduced
startup by about 1.7%. A second profile showed 24 subset builds covering 138
function instances and 2,136 instructions. The follow-up gives each checked
program function a stable session symbol. A newly compiled subset defines only
function bodies not already materialized in that session; other members become
external declarations and resolve to earlier module definitions. Per-module
entry wrappers remain uniquely named for indexed execution.

This does not bypass source checking or change checked-CFG fallback. It
preserves lazy subset discovery while avoiding repeated body emission inside
overlapping subsets.

## Ownership and invariants

- One `StrategyCallExecutor` owns one ORC session for one checked program.
- Each compiled subset handle retains the shared session while its entry
  pointers can be called; destroying the executor releases all modules and
  the session after dispatch stops.
- Compilation remains serialized by the existing single-owner executor.
- Session identity plus source function index gives each function definition a
  stable, program-unique symbol. Session-scoped module identifiers prevent
  entry-wrapper collisions.
- Successfully published function identities are recorded only after module
  materialization and symbol lookup succeed. A symbol-resolution failure
  poisons the session so later functions use checked fallback rather than risk
  duplicate or partially published definitions.
- Standalone function compilation and AOT object loading retain their existing
  ownership paths.

## Acceptance

Build and run native baseline unit tests, run the three current response
contract probes, then execute ten alternating VJ/Node cold-source pairs with
startup tracing disabled. Compare absolute distributions and confidence
intervals, and verify route status/body/header parity. A compile-event
reduction without end-to-end improvement is not a performance success.

## Current result

The session-only build passed two focused native C++ tests and the three-route
response probe. Ten uninstrumented source-lane pairs measured 735.85 ms
readiness (95% interval 730.62–737.61 ms), 12.04x Node. The follow-up
deduplication build also passed those tests and route checks. Its ten
uninstrumented pairs measured 671.42 ms readiness (669.39–680.75 ms), 10.98x
Node; all-path readiness was 849.66 ms (13.46x), throughput was 0.661x Node,
p95 was 1.267x, RSS was 1.777x, and CPU remained unknown. These sequential
sweeps are not an interleaved A/B, and the workload validates three routes
only; full application parity is not established.

An instrumented diagnostic reduced backend compile duration from 716.47 ms to
638.12 ms, including pre-readiness time from 536.70 ms to 471.24 ms. The
per-subset baseline diagnostic had 730.46 ms aggregate compile duration and
549.34 ms before readiness. The backend-compile event count remains 24; the
improvement comes from avoiding duplicated function-body work, not from
reducing event count. Startup remains 10.98x Node and fails the 2x gate. See
the [session-only paired data](../plan/evidence/cpp-native-shared-orc-session-uninstrumented-releasefast-node-paired-2026-10-01.json),
[deduplicated paired data](../plan/evidence/cpp-native-deduplicated-functions-uninstrumented-releasefast-node-paired-2026-10-01.json),
and [deduplicated startup diagnostic](../plan/evidence/cpp-native-deduplicated-functions-startup-diagnostic-2026-10-01.json).

After the deduplication change, all five `-Dcpp-solution` ReleaseFast product
builds succeeded: `cpp-native-baseline`, `cpp-typed-slot-interpreter`,
`cpp-tiered-jit`, `cpp-trace-jit`, and `cpp-whole-program-aot`. The same three
VJBlog route probes returned matching status, content type, security header,
body size, and SHA-256 for `/health`, `/api/posts`, and `/api/metadata` across
all five builds. This verifies cross-strategy compatibility for that route
subset only; it adds no performance claim or full-application equivalence.
