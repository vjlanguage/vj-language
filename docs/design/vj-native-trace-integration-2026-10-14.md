# Native trace versions in the unified catalog

Date: 2026-10-14. Status: implemented, reviewed and verified for the scoped native trace boundary; full replacement acceptance remains incomplete.

Current ordinary Blog publishes eight trace plans but executes zero trace
instructions because native runs first. Compile a trace-specialized function
version inside the existing catalog and publish the plan only with executable
specialization. Compare metadata-only checked-loop traces, a separate trace VM,
and bounded native region lowering. Select bounded native lowering with the same
checked frame and cursor. [V8 Maglev](https://v8.dev/blog/maglev) preserves explicit
frame reconstruction; [LuaJIT profiling](https://luajit.org/ext_profiler.html)
distinguishes native execution from interpreter/compiler activity. Neither's
performance numbers are VJ evidence.

## Boundaries, lifetimes and failure

- Trace plans pin their exact checked program and admit its lazy function plan
  before inspection. Nonempty contiguous nonallocating, nonshared, reference-free
  regions are candidates. A parameter-only zero-operation plan is not executable
  specialization and must decline. Unsupported native operations decline the
  candidate; ordinary typed/native execution remains available.
- A trace version retains the same generation/token/ABI/roots as JIT versions.
  Private compilation precedes retirement-checked publication. Publish code and
  plan under the existing publication mutex. Later scalar-only JIT work must not
  downgrade an already published trace version. No new runtime or catalog.
- At any region entry, check that the entire remaining region fits the quantum.
  Insufficient budget hands back the uncommitted cursor with no debit or effects.
  Once admitted, omit redundant per-operation zero-budget tests but still debit
  and commit each successful instruction. Resumes in the middle check only their
  suffix. Helpers can hand back at their exact cursor and refund failed debit.
- Keep source/result initialization checks, native scalar rules, local moves,
  helper error contracts and canonical materialization. Calls, branches, shared
  state, allocation and reference results remain ordinary boundaries. Root caches
  never span collecting/effectful helpers.
- Existing diagnostic accounting gains an optional native trace-completion
  callback. Count completed native region suffix instructions separately from
  checked-loop trace instructions. Partial regions and failed operations are not
  reported as completed native traces. The callback is noexcept, observation-only
  and scheduler-thread owned; disabled profiling supplies no callback. Cache
  invalidation follows the callback's native ABI scratch clobbers.
- The internal control/frame ABI changes; advance the native image emitter
  version and reject older images into existing checked fallback. Reacquire fresh
  artifacts and binaries. No compatibility adapter or benchmark-only mode.

## Acceptance and disposition

Test scalar/JIT/trace same-catalog identity and exact result; full-budget native
trace completion; quantum-one no-debit handoff and existing checked recovery;
mid-region suffix entry; no-profit/empty decline; monotonic publication and
retirement. Verify Fast/Safe, scheduler/GC, owner/compiler-owner/middleware/Blog GA,
ordinary short/long workloads and independent source/artifact startup. Retain
failures and exact identities. No Node comparisons before the full replacement.

Runtime-core placement removes dormant promotion and lets agents verify actual
native specialization for backend workloads. Complexity includes bounded region
entry guards, executable version ordering and optional completion diagnostics.
Guard removal is a lowering fact, not proof of net speed improvement: guards,
resume entries and diagnostics have costs. Full five-tier and all quantitative
acceptance remain incomplete until their current evidence proves them.


## Implemented migration and current evidence

The separate checked trace loop/scalar executor and cursor trace metadata were
removed; every native handoff resumes the ordinary typed-slot loop. Plans pin the
exact checked program. Trace code and metadata publish together in the one catalog.
Scalar-only publication cannot replace a trace version. A trace version that also
removes scalar loads satisfies lower JIT capability without recompiling another
owner. Unsupported native regions and empty plans do not publish specialization.

Native control is24 bytes and frame completion callback is appended. Native image
emitter version3 rejects preceding version2 into checked fallback. Cost-profile
schema v4 replaces the obsolete checked trace count with completed native suffix
instructions. Disabled diagnostics supply no callback; guard/callback checks still
have costs and no net speedup is claimed. The completion counter is rooted native
execution only and excludes partial regions, failed operations and borrowed calls.

Evidence: `../plan/evidence/native-trace-integration-20261014T144758Z/`.
Fast/Safe, scheduler/GC, owner/compiler-owner/middleware/Blog GA pass. Five ordinary
65-response rounds each complete564 native trace instructions with two compiled/
published trace versions. A distinct2049-response GC-policy run completes83967
native trace instructions with eight compiled/published trace versions. SQL and
status/body/header/shutdown oracles pass; repeated baseline emissions remain zero.
Independent startup cohorts and all raw commands/identities are archived. Wider
trace coverage, full cancellation/AOT correctness and quantitative thresholds
remain incomplete. No Node comparison ran.
