# Native budget accounting has one aggregate owner

Status: reproduction and boundaries recorded before the runtime change.

## Confirmed baseline

Current Linux x86 producer c94db170 validates the scalar identity/constant fixture
through ordinary source execution. Its global native counter is 38,201 and the
sum of rooted native budget counters is 34,730. The excess 3,471 exactly equals
scalar-leaf completions. All twelve retained ordinary service profiles have zero
leaf completions and no excess; this defect is not attributed as their measured
performance bottleneck. No performance score or ratio follows from this fixture.

Both callers of run_native_direct_call are native callbacks. However, the
checked CALL_DIRECT loop can enter run_native_machine_call independently of a
rooted native span. Its nested callbacks therefore do not always have an
aggregate owner. A deletion-only prototype removes the duplicate under rooted
ancestry but cannot conserve work under this checked-to-native bridge.

Make machine entry accept an explicit internal budget ownership: Borrowed from
a native callback, Independent from the checked CALL_DIRECT bridge. An
Independent entry records its real native run/entry and consumed budget under
the selected tier. Borrowed execution retains only the existing overlapping
child view. A scalar leaf records completion and feedback, never an aggregate
contribution. Rooted tier counters identify outermost native budget segments,
including the managed callee of an Independent checked-to-native entry.

## Comparison and design

[V8 RuntimeCallTimer](https://chromium.googlesource.com/v8/v8/+/cab1c91c3e46b32fcad3b54844a8336a51d4c925/src/logging/runtime-call-stats.h)
keeps a parent timer and pauses it while measuring a child. The
[Go profiling guide](https://go.dev/blog/pprof) distinguishes direct and cumulative
attribution. VJ keeps inclusive accounting with one explicit outermost owner per native
segment and removes the extra leaf aggregate contribution. Leaf completion counts and per-callee
feedback remain separate observations. It does not apply timer subtraction to
instruction counts or add another counter/selector/ABI.

## Invariants, lifetime and failure

- Every outermost native segment records its budget delta exactly once,
  including nested machine/leaf execution. A checked-to-native entry owns its
  own segment. Global native work equals the outermost/rooted tier sum and must
  cover every completed scalar-leaf charge. Borrowed child totals remain
  overlapping observations, not additional aggregate contributions.
- Scalar leaf completion, published value, remaining budget and callee feedback
  stay unchanged. No checked cursor, fallback, deoptimization, scheduler, GC/root,
  host effect, allocation or cancellation behavior changes.
- Counters are diagnostic-only, scheduler-thread owned, with existing overflow
  rules and process lifetime. Disabled profiling has no new work.
- Retain separate checked attempts and native charged budget: PHI/terminator and
  failure semantics still differ. This fix alone does not establish an
  instruction-share denominator or completed-instruction count. Those stay unknown.
- Historical source/producer results remain untouched. A changed runtime needs a
  fresh producer identity and applicable current correctness requalification.

## Acceptance

The real VJ fixture must return its exact expected output, exercise at least one
scalar leaf completion, and conserve aggregate/rooted budget. The c94 counter
conservation check must fail before the fix and pass after the changed maintained
product build. The C++ fixture also begins a caller on checked execution before
baseline publication, then publishes the catalog at its quantum boundary. Its
already-proved machine callee invokes a scalar leaf: this real publication
transition must report five independent native budget units, not zero. A
rooted-parent control reports seven native units, with no nested double count. Keep raw commands, output, profiles, child retirement and source
identities. Verify representative ordinary services and complete current
prerequisite before further comparison work. Never use this functional fixture
as a performance comparison.

Backend/automation benefit is reliable runtime diagnostics for direct helpers.
Agent benefit is one attributable aggregate owner. Placement is the core native
call boundary; one aggregate update is removed and the independent machine-entry owner is
made explicit. Application improvement,
Node ratios and performance confidence intervals remain unknown.
