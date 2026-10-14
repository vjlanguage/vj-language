# C++ checked integer division and remainder

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Implemented contract

The shared checked-IR lowering owner validates I64 declared instruction types,
result types, and both operands before emitting compiler-owned runtime primitive
module 20. Divide and remainder preserve truncation toward zero. Division by zero
fails execution before subsequent application effects. INT64_MIN divided by -1
returns INT64_MIN, and its remainder is zero, preserving the existing VJ integer
contract without invoking undefined C++ signed division.

The runtime requires two canonical Int values and returns a canonical Int. This
uses the existing compiler-owned runtime-call mechanism; it is not direct machine
instruction lowering and its call cost has not been qualified by an application
benchmark.

## Evidence

`docs/plan/evidence/cpp-integer-division-five-source-2026-09-30.json` records five
successful flag-selected builds, binary and source hashes, and ten source results.
Each normal fixture returns 42 and checks signed division, signed remainder and
the minimum-integer boundary. Each zero fixture fails with Division by zero and
never prints its subsequent-effect sentinel. These short source fixtures establish
correctness only. They do not establish JIT promotion or application performance.

The complete VJBlog source path passes frontend checking but remains rejected in
adminReadRoutes::text when lowering an F64 variant payload. Complete application
startup, throughput, p95, CPU per valid response, and memory remain Unknown for
all five strategies. Rust source and Cargo builds are outside this work.
