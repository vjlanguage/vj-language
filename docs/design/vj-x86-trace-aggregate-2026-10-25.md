# Execute admitted nonallocating trace kernels through the common owner

## Baseline and root cause

Producer `ad5167c5` passed full product/cursor tests and three unchanged service
rounds. The pinned scalar CFG ABI defines RECORD_PRIMITIVE23 and ARRAY_PRIMITIVE24;
they are not global operations. Source Blog retains roughly582 record and1,050
array checked attempts per round; AOT retains585 and943. Rooted handoff opcodes
mirror those counts, while borrowed exits are mostly LOAD_LOCAL9. CPU attribution
and Node performance remain unknown.

TracePlan admits non-Boundary nonallocating aggregate plans with a reference-free
result. The x86 checked_operation emitter unconditionally rejects trace_operation_,
even though its ordinary baseline helper supports those same plans. The real
rooted-kernel trace fixture explicitly expects two scalar aggregate checked
fallbacks at large quantum. This is semantic admission versus emission mismatch.

## Design comparison

[V8 Sparkplug](https://v8.dev/blog/sparkplug) preserves interpreter-compatible
frames and shares semantic builtins. Reuse VJ's existing authenticated synchronous
operation callback inside an already-admitted nonallocating trace region. Reject
a second trace runtime, another value/GC model, broad trace eligibility changes,
or withholding valid baseline operations behind a permanent unsupported selector.

[LLVM safepoints](https://llvm.org/docs/Statepoints.html) require live references
to be identifiable at collection boundaries. VJ keeps its existing rooted operand
slots and forbids allocation/collection inside these trace helpers. This is a
design comparison, not adoption of LLVM statepoints or a moving collector.

The backend/automation benefit is fewer checked dispatches during ordinary
record reads and array length operations. Agent verification uses one admitted
plan and explicit cursor/status assertions. Placement is the existing core x86
emitter; no language API, package, runtime, or ABI is added.
The implementation comparison also checks V8
[BaselineCompiler::VisitGetNamedProperty](https://github.com/v8/v8/blob/main/src/baseline/baseline-compiler.cc),
which emits a CallBuiltin to the admitted property owner. VJ uses its checked
operation owner instead of copying property semantics into a second trace engine. Complexity is one
emission guard and regression coverage; workload CPU benefit remains unmeasured.

## Invariants before implementation

* Retain TracePlan's exact checked program/function/frame and operation proof.
  An in-trace helper must be nonallocating. Do not relax Boundary, variant/optional,
  reference-result or host-effect admission. Ordinary allocating kernels keep the
  existing non-trace capacity/retry owner.
* Arguments and managed operands remain rooted checked slots under the existing
  lexical native borrow. No collection, scheduling, retained frame view or new
  host effect is introduced. Only staged publication by the same operation owner
  commits a result. Trace regions remain straight-line and bounded by their
  existing suffix-budget admission.
* Success advances once and can finish the current trace suffix. Handoff refunds
  only its uncommitted operation, preserves already committed prefix and exact
  cursor/remaining budget, and uses the checked fallback boundary. Rejected,
  Exception or missing helper never execute a suffix or replay prefix work.
* trace_completed_instructions records successfully completed region suffixes,
  not every partially committed native operation. A partial prefix remains charged
  native quantum with zero completed-trace credit. Resuming at the declined
  instruction begins a fresh suffix and credits only that suffix if completed.
  Native charged units and completed trace units still overlap; no instruction
  share or performance claim follows from them.
* Preserve attempt/exit callback pairing and reset per-entry trace accounting.
  Publication/retirement/invalidation keep existing epoch and owner lifetimes.
  Scheduler thread owns live frames; background compilation reads immutable plans
  and publishes code through existing synchronization. Cancellation and GC occur
  only through existing quiescent boundaries; no ABI or ownership changes.

## Acceptance

Establish raw runtime/image RED with a three-operation trace: committed integer
prefix, scalar record read or array length, then arithmetic suffix. Check Success,
Handoff, Rejected, Exception, missing callback and insufficient budget. Verify
cursor/budget/results, no prefix replay, zero completed-trace credit on decline,
and only resumed suffix credit after retry, with attempts/exits paired. A zero entry budget yields in the native prologue;
a positive budget smaller than the trace suffix hands off with Budget.

Strengthen the existing real fourteen-operation rooted-kernel fixture: admitted
large-quantum trace aggregates must no longer execute checked; consume returned
record/array/string values and preserve its small-quantum fallback, per-step GC
and existing cancellation tests. Full cursor/product/code-memory/CLI graph must
pass before freezing source. Then run three exact source/program/AOT coordinated
GC-stressed service rounds with the same161 VJ inputs and service oracle. Report
all rows/variation, including regressions, named opcode counts and exact identities.

Use4GiB CLI/cursor and6GiB product-test compile claims, isolated x86 roots and256MiB evidence
budget with live224MiB stop/32MiB retirement reserve. Deduplicate only verified
completed immutable payloads under lock. Complete current correctness remains
required before new Node comparisons; all performance/overall completion metrics
remain unknown until independently qualified.
