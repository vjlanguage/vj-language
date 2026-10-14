# C++ typed program globals

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implementation and qualification in progress. No application performance claim.

## Confirmed cause and ownership decision

The source lowerer rejects every global except Boolean and integer values. The
B program validator separately limits global descriptors to its early type range.
These restrictions reject checked application state before execution. They are
execution coverage defects; no profile establishes their contribution to startup
or response costs.

Use the existing program-owned global slot table for every supported checked
non-void value representation. Do not add a parallel object store or interpreter.
The compiler assigns stable global indices and retains checked pointee types;
loads and stores require matching checked representations. Initializer functions
run in their existing dependency order before entry. Reading an uninitialized
global fails instead of fabricating a default value.

Executions and async children share the same global owner. Workers do not access
this state; source mutation belongs to the scheduler owner thread. Managed roots
include every initialized managed global, independent of activation liveness.
Closure marking includes initialized callable globals. Program destruction owns
the final release. Task reclamation remains a separate unresolved scheduler issue.

## Boundary invariants

Global descriptors admit supported non-void slot types. Initialized descriptors
must match the common tagged-slot contract, including Boolean payload validity,
nullable absence, primitive auxiliary fields and the correct heap/Task arena at
execution creation. Uninitialized values are ignored until a checked initializer
stores them. Store/load use the existing instruction validation and shared slot
owner; they must not allocate an alternative global path.

No new ABI layout is introduced. Exact aggregate/callable type validation beyond
representation equality must be audited separately; broadening representation
admission does not prove nominal identity safety for arbitrary external programs.

## Qualification gates

Verify ordinary source globals for strings, arrays, records, callables and nullable
values; mutation identity; initialization order; async suspension; managed collection
and malformed external descriptors. Re-run VJBlog to identify the next actual
execution rejection without weakening its workload. Qualify each A-E backend
independently; B qualification does not establish native/JIT/AOT support. Full
application benchmarks remain Unknown until equivalent behavior succeeds.

Rust and Cargo code are outside this change.

## Initial qualification evidence

The B product/frontend build and four focused component tests pass. Ordinary
source string, array and record globals preserve mutations across an await and
return 42. The existing initialization-order fixture also returns 42. Read-only
review found no actionable issues in descriptor admission and arena validation.

The broader fixture remains rejected. Isolated probes distinguish three further
defects: null initializers create pointer constants without a pointee; a mutable
global captured by a lambda is treated as a shared local capture; a capture-free
global lambda initializer produces an invalid CFG function identity. These gates
remain open; successful representation admission does not establish complete
global support. VJBlog now reaches a missing pointer-edge rejection reported
while retaining `_vjJsonParseValue`. No type-graph validation was relaxed.

[Raw evidence](../plan/evidence/cpp-typed-global-storage-2026-09-30.json) includes
failed and successful probes. Application startup and sustained metrics are
still Unknown. A/C/D/E have not been qualified by this B checkpoint.

## Typed absence and reference presence checkpoint

Both global initializer owners now construct `IR_OPTIONAL_NONE` from checked
storage for null initializers. Reference optional operations share the existing
optional boundary: canonical Null represents absence, while present String/Bytes
handles are validated by ValueStore and returned without extra boxing. Empty
content remains present. Null comparisons use presence for supported checked
primitive/reference inner types instead of producing an untyped pointer constant.

The B product/frontend build and four focused component tests pass. Native tests
cover empty present strings, wrong handle kind, foreign arena, malformed Null and
absent unwrap failure. Ordinary nullable String globals survive await and return
42. The array/record/string global and primitive coalescing regressions return 42.
Read-only review found no actionable issue in initialization or optional handling.

Bytes-null comparison still fails semantic checking, and global closure capture
still fails its shared-local ownership check. VJBlog advances beyond the missing
pointer-edge rejection but rejects an erased/unsupported type graph reported
with `_vjJsonParseValue`; its exact owner needs further investigation. The earlier
host diagnostic must not be treated as proof that the pointer defect belonged to
that host. [Evidence](../plan/evidence/cpp-nullable-global-source-2026-09-30.json)
records both passing and failing source cases. Full application execution, A/C/D/E
qualification and every application performance metric remain incomplete/Unknown.
No Rust/Cargo code was modified or built.
