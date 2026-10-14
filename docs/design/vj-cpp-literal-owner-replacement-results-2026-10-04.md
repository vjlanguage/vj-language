# C++ Checked Literal Ownership Replacement

Status: source literal production and derived execution binding implemented;
focused literal and complete source-frontend gates passed. Five ordinary products
were built and retained, and all 180 source plus 45 storage-profile gates passed.
Complete equivalent application acquisition, independent replay, database
archival, and publication are complete. One individual trace-JIT rollback-write
p95 pair fails the initial performance gate. Artifact encoding/loading remains
unimplemented.

## Implemented boundary

`CheckedExpressionCfg` now copies string bytes into `CheckedProgramLiterals`
and emits a program-local literal identity. Function, lambda, and global
initializer producers use this one representation. They no longer allocate
runtime strings or write value-store payloads into checked string instructions.
The old value/root parameters and fields were removed from this producer.

`BoundProgramLiterals` validates every string instruction's identity and result
type before allocating runtime values. It builds rooted strings in the execution
value store and derives instruction arrays with the appropriate handle payloads.
Original checked instructions retain their literal identities. Functions without
string constants continue to borrow their unchanged instruction storage; this
avoids copying data that requires no binding. Runtime string execution keeps the
existing immediate-handle convention and gains no per-instruction pool lookup.

`CheckedSourceProgram` owns both the checked literal bytes and derived binding,
and publishes ABI views only after binding succeeds. Runtime roots are exposed
from that binding; the default empty owner returns an empty root span. The unique
value-store address remains stable across program movement. Source functions,
lambdas, globals, initialization order, types, and all five strategy flags retain
their existing checked semantics.

This replaces one process-dependent part of the source program representation.
It does not yet finish the separation of all checked data and execution resources:
aggregate layouts, the enclosing execution owner, common full-program validation,
artifact input identity, codec, and ordinary selection/publication remain future
work under the [artifact ownership decision](vj-cpp-checked-program-artifact-decision-2026-10-04.md).

## Review and executed gates

Read-only C++ review approved the production changes, positional test migrations,
literal test, and CMake registration. It identified two issues before acceptance:
an empty-owner root dereference and a test incorrectly treating payload inequality
as cross-store identity. Both were corrected. Store ownership is carried in the
value's auxiliary field; wrong-store access remains rejected.

- The new `cpp-checked-program-literals` test passed through CTest with assertions
  enabled. It covers embedded NUL/non-ASCII bytes, empty and duplicate literals,
  unchanged source IDs, mixed literal/nonliteral functions, binding the same
  tables into separate stores, wrong-store rejection, movement plus GC rooting,
  negative/out-of-range/wide IDs, invalid result types before allocation, and an
  empty program.
- Ordinary `test-cpp-frontend` passed with
  `-Dcpp-solution=cpp-native-baseline -Doptimize=ReleaseFast`. It recompiles and
  runs the complete checked frontend ownership/record regressions, including
  the migrated direct source call sites.
- Five serialized ReleaseFast product builds passed using the distinct
  `-Dcpp-solution` flags. All 124 retained product files and 3,399 Rust/Cargo
  inputs reverified unchanged after builds. All 180 ordinary source gates and
  45 normal storage-profile/rejection gates passed with terminal zero qualifier
  invocations and final input/product checks.
- The first component target invocation failed because the existing CMake tree
  had not been regenerated to include the new test. Reconfiguration succeeded,
  the target then built, and the retained test invocation passed. This build
  discovery failure is preserved separately from executed correctness results.

Receipts, logs, JUnit, changed source copies/hashes, the reviewed five-product
builder, and ordinary source/profile qualifiers are retained in
`../plan/evidence/cpp-literal-owner-replacement-2026-10-04/`.

## Measurement and completion boundary

The expected functional result is that checked literal tables no longer depend
on one process's value handles. This is not a request-performance optimization.
Literal byte storage and derived instruction arrays add startup and memory work;
the ordinary application matrix must quantify that cost before admitting a new
performance result. The prior accepted five-policy comparison belongs to the
earlier pinned generation and is not a measurement of this replacement.

The new thirty-cohort comparison retains 600 comparative application processes
and 26,200,000 validated load responses. All 33 producer invocations terminated
successfully. Independent replay passed, and all thirty final databases were
archived and independently rechecked before publication. All 3,399 Rust/Cargo
inputs remain unchanged.

| Metric | Range of cohort median paired VJ / Node ratios |
|---|---:|
| Cold-source first valid health response | 0.718997–0.856985 |
| Sustained public-read throughput | 1.094525–1.222666 |
| Persisted-edit throughput | 1.013909–1.293999 |
| Sustained-read CPU per validated response | 1.138731–1.185742 |
| Persisted-edit CPU per validated response | 1.056480–1.222668 |

These medians do not cancel an individual failure. Trace JIT under rollback +
FULL in write round 10 records p95 19.145792 ms versus Node 8.909750 ms, a paired
ratio of 2.148858. This generation therefore does not pass every individual core
gate. Its cause remains unknown; neither other passing rounds nor the earlier
generation's passing capture closes that investigation. Absolute values, ranges,
all metrics, the retained failure, and provenance are in the
[complete five-policy results](vj-cpp-literal-owner-five-policy-results-2026-10-04.md).

No Rust or Cargo implementation change is authorized or required. Warm artifact
startup, default product transition, and broader workload/platform gates remain
incomplete. The goal remains active.
