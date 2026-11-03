# Per-Tier Native Version Dispatch

## Problem and boundary

`ComponentBaselineCode::FunctionState` currently publishes one `Version*` for
all optimizing products. A generic optimizing version and a trace version share
that pointer. Trace publication replaces the generic version, while
`ComponentJobFrames` independently selects and records baseline, JIT, or
optimized entry. This makes the selected tier differ from the code that runs,
and makes trace accounting depend on publication order.

The change is limited to native code-version publication and selection for one
function in one immutable checked-program generation. It does not change the
checked program, value representation, scheduler, root maps, ownership,
host-effect boundaries, cancellation, or source/program/AOT package contract.

## Decision

Keep the existing native baseline entry, generic optimizing version, and trace
version as distinct generation-owned code versions. Publish the optimizing and
trace pointers independently with release stores; select an explicit entry
kind at invocation with acquire loads. JIT and optimized observations may use
the same generic optimizing code, but their feedback thresholds and accounting
remain distinct. A trace can no longer replace the generic version.

This follows V8's model of tier-up as an explicit dispatch change while keeping
older code valid for active frames, and LLVM ORC's rule that generated code
resources remain owned by an explicit lifetime handle until reclamation. VJ
uses its checked-program generation as that owner and does not reclaim a
published version while the generation is pinned.

## Invariants

- Baseline, generic optimized, and trace entries belong to the same checked
  program and function identity.
- Publication stores each immutable version in generation-owned retention
  before release-publishing its raw pointer.
- Invocation selects one explicit kind. Trace execution increments trace
  attempts; generic JIT/optimized execution cannot execute a trace version.
- A missing, stale, retired, or unsupported selected version returns to the
  exact checked cursor with no committed operation skipped.
- Trace failure, exit, cancellation, and invalidation preserve the checked
  continuation and existing root/scheduler protocol.
- A newer generation never observes pointers retained by an older generation;
  in-flight owners pin the old generation until they finish.

## Concurrency and lifetime

Compilation remains asynchronous. A publication mutex serializes retirement,
retention-vector mutation, and pointer publication. Readers acquire-load only
the pointer for their explicit entry kind while holding the frame's generation
owner. Retained versions are reclaimed with that generation after all frames
and compiler tasks release it. There is no per-call shared-pointer ownership
operation and no cross-generation pointer reuse.

## Failure, fallback, and migration

If compilation or publication fails, the missing tier remains unavailable and
the existing baseline or typed-slot path continues. If retirement wins before
publication, the version is discarded. If a selected pointer is absent at
invocation, dispatch falls back before executing native code. Existing serialized
AOT images continue to use their authenticated baseline entry as the optimized
entry when no separately emitted optimizing version exists. Migration changes
only the internal `ComponentBaselineCode::run` call contract; the fixed-size
native cursor ABI and checked artifacts do not change.

## Acceptance

Run the focused component product/version-publication tests on ARM64, then the
source/program/AOT service correctness cohort with GC stress. Verify generic
optimized and trace entries can coexist, exact selected-tier counters match
actual entries, trace attempts/exits/completions reconcile, cancellation and
retirement return to checked execution, and output/database/shutdown parity is
unchanged. Re-run a matched ordinary ARM64 cohort before claiming performance
gain. Keep x86 correctness-only and target evidence isolated.

## Mature implementation references

- [V8 tiering](https://github.com/v8/v8/blob/main/docs/runtime/tiering.md)
  separates tier choice from code generation and retains active code across
  tier-up; VJ applies that separation to its generation-pinned dispatch.
- [LLVM ORC resource management](https://llvm.org/docs/ORCv2.html) ties
  generated-code reclamation to explicit resource ownership; VJ uses the
  checked-program generation as the reclamation boundary.
