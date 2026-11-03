# Native reentry after checked progress

## Evidence and root cause

The x86 managed-local producer `d59976cf2401060031daea65728ad697862154770de8ca1bd303b76d77c8771b`
passed the product suite and three coordinated source/program/AOT service rounds.
Local LOAD/STORE handoffs became zero, yet source Blog still executed 32,953
checked loads and 18,369 checked stores in round 3. `advance()` performs native
dispatch once, sets `native_handoff_fallback`, then runs a checked-only loop.
Later advances clear that flag only after trace publication. This turns an
instruction boundary into an activation-wide suppression policy.

## Alternatives and mature implementations

[V8 Sparkplug](https://v8.dev/blog/sparkplug) uses interpreter-compatible frames
and shared builtin execution. [GraalVM OSR](https://docs.oracle.com/en/graalvm/jdk/21/docs/graalvm-as-a-platform/language-implementation-framework/OnStackReplacement/)
explicitly transfers current interpreter state into compiled execution.
Neither concept requires duplicating language values or a scheduler.

Adding another opcode callback can reduce individual handoffs but cannot repair
the suppression policy. Reenabling only at scheduler boundaries leaves ordinary
inline checked operations suppressing the rest of a large quantum. Blindly
reenabling at every instruction can retry the same uncommitted operation and
mistake deoptimization for a capability miss.

Use one dispatch loop over the existing frame/cursor. It alternates a native
span with one checked step. Inline cursor metadata distinguishes no fallback,
an instruction handoff awaiting checked progress, and deoptimization. This
belongs to the core execution owner and benefits backend/automation workloads;
there is no new public API, runtime selector, value/GC model or eligibility cache.

## Invariants before implementation

* Ordinary handoff records the exact block/instruction, predecessor and entry
  state. It cannot retry at that cursor; checked progress to another cursor
  permits native selection, including a resumed self-edge entering its block.
  Loops may revisit an operation only after doing charged checked/native work.
* Native terminal mismatch or uninitialized exit marks deoptimization. Checked
  execution owns the rest of that activation; ordinary handoff cannot overwrite
  that state or resurrect its native version. New activations start clean.
* Reentry preserves the existing tier decision and never increments invocation
  feedback. Normal scheduler feedback still observes total completed charged
  work at the existing boundary.
* Each native span accounts only its own entry quantum minus exit quantum.
  Boundary steps still include all earlier checked/native work in this advance.
* Checked and native execution share the same lexical frame borrow, rooted
  storage, initialized flags, operation plans and immutable program generation.
  Native callbacks cannot retain views. No additional collection point is added.
* Effects, managed calls, await, cancellation and shutdown keep their existing
  completion owners. Reentry occurs after committed checked progress; pending
  effects cannot be replayed. Strict borrowed-callee admission stays unchanged.
* Retired or unavailable code falls back through the existing checked owner.
  Native scope accounting ends before checked execution resumes.
* The state is bounded per-cursor inline metadata, with no allocation or shared
  concurrency cache. Only the owning scheduler thread mutates it. Runtime and
  AOT paths use the same dispatcher; architecture qualification stays separate.

## Acceptance and migration

Reproduce failure with real checked record-copy/constant alternation, including
64 handoffs in one quantum. Assert exact checked/native charged counts, valid
result, bounded native attempts, and no artificial JIT/trace heat. Test one-step
quanta, effect completion followed by a native suffix, same-site prevention and
persistent deoptimization state. Keep collection/cancellation and existing
five-tier product regressions. Then build the x86 product and acquire unchanged
service workloads with GC stress.

Freeze test sources and producer after all product regressions pass and before
the first service acquisition. Verify identity stability before repeated rounds;
retained evidence budget is 256 MiB, with immutable byte-verified deduplication
only after each cohort completes. No Node comparison is allowed until full
current correctness admission; performance and instruction shares with mixed
counter units remain unknown.
