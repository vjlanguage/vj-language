# Component Execution Tier Owner

## Decision

The component product runtime now passes one immutable `ComponentExecutionTiers`
owner from runtime construction through root submission, synchronous submission,
HTTP callable submission, and asynchronous child-frame preparation. The owner
is bound to one `CheckedComponentProgram` and rejects a native baseline from a
different program generation.

The owner currently exposes four execution modes required by the replacement
runtime, plus the eager native artifact used by promotion:

- `TypedSlotInterpreter`: the checked C++ frame loop remains the correctness
  fallback when native code is absent or hands control back;
- `NativeBaseline`: the qualified direct-code catalog runs against the same
  frame, cursor, helper, root, and scheduler contracts.
- `NativeOptimized`: an eager direct-code catalog for the same checked program.
  It is prepared only after the first observable result and selected after the
  per-function promotion threshold, removing first-use code emission from the
  promoted path without changing the handoff ABI.
- `TieredJit`: a per-function machine artifact published only after invocation
  feedback crosses the promotion threshold. Compilation runs in an owner-
  managed background task, then publishes atomically; it can fail without
  removing the lower tier. The owner waits for outstanding tasks at teardown.
- `TraceSpecialized`: an immutable hot-path plan for a synchronous, single
  basic-block function. Its block identity is guarded at the frame boundary;
  any mismatch falls back to the checked loop.
- `AotPackage`: checked artifact launches can request eager publication of the
  complete machine catalog before user execution. The artifact is still fully
  authenticated and semantically checked first; the AOT owner is the same
  runtime tier owner.

The native tier owner is now prepared lazily. Runtime admission publishes the
typed-slot tier first; direct-code memory is allocated only after the first
observable result and before a later promotion candidate. The baseline catalog
remains lazy per function, while the optimized catalog eagerly emits every
admitted function once prepared. A failed optional preparation keeps the lower
tier available.

The old per-frame `ComponentBaselineCode` selector has been removed. Frames no
longer receive an independently selected backend; they receive the shared tier
owner. Async child frames retain that exact owner, so promotion cannot silently
change the checked program or value domain across an await boundary.

## Invariants

- A tier owner and its native baseline must reference the same immutable checked
  program object.
- The optimized artifact must reference that same immutable checked program;
  it is not a second semantic or value owner.
- All tiers use the existing frame layout, value arena, task arena, root
  publication, host helpers, quantum, cancellation, and shutdown contracts.
- Native handoff returns to the same cursor and checked loop. It does not decode
  machine state into a second runtime representation.
- A missing native baseline is valid and leaves the typed tier available.
- JIT, trace, and AOT artifacts publish through this owner; AOT is explicitly
  identified as `Kind::AotPackage` while sharing the same checked program and
  value/runtime owner. Broader language coverage and serialized native-image
  portability remain separate acceptance work.

## Verification

The guarded build, VJ Blog async HTTP product gate, component product-owner
check, startup-trace check, capability registry, and `git diff --check` passed
on 2026-10-11. These checks establish structural and product correctness for
the implemented interpreter, baseline, JIT, optimized, trace, and eager
checked-package modes; they do not establish Node.js performance parity or a
portable serialized native image.

## Product trace integration

Tier publication and promotion events are now emitted through the component
runtime's existing startup-trace callback. The benchmark diagnostic adapter
accepts these events alongside legacy event records, while ordinary runs keep
tracing disabled. This keeps tier observability attached to the unified runtime
owner and avoids a second VM-only trace path.

## Trace execution boundary (2026-10-14)

The first trace implementation only selected a pre-indexed basic block; it
still executed the ordinary checked loop one instruction at a time. That was a
selector optimization, not a specialized tier.

Trace publication now classifies a plan as executable only when the whole
straight-line block has authenticated, nonallocating operation plans with no
boundary operations, calls, local moves, or reference-producing results. The
frame executor batches that immutable operation sequence through the existing
serialized noncollecting kernel. The ordinary terminator, quantum accounting,
root model, and fallback loop remain authoritative. Any operation outside the
proof boundary stays on the checked path and prevents the batch fast path.

The component tier test now asserts that its published trace is executable,
not merely present. This does not claim that every function is traceable or
that trace promotion alone establishes Node.js parity; it establishes a real,
restricted specialized executor with an explicit deoptimization boundary.
