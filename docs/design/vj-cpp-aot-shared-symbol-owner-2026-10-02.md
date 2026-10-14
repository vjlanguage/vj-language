# AOT Shared Symbol Ownership and Demand Materialization

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implemented and retained after controlled comparison;
overall goal incomplete.

The ten-pair controlled comparison supports a 4.69% reduction in CPU per
validated response and a 6.90% reduction in end RSS. Throughput and p95 changes
remain inconclusive. Five current products passed component, ordinary module,
uncalled-body rejection and lifecycle checks. AOT still fails the sampled CPU
gate at 2.5329x Node. See the [measured report](vj-cpp-aot-shared-symbol-five-result-2026-10-02.md)
for absolute values, intervals, reproduction and remaining limitations.

## Evidence and alternatives

The accepted AOT path emits a separate object and creates a separate loader for
each called root's synchronous closure. The 10,000-response diagnostic recorded
60 objects, 219 function appearances, 89 distinct functions and approximately
984 ms worker CPU. An eager single-object experiment removed duplication but
compiled 257 functions and consumed approximately 2,041 ms worker CPU. Its
controlled throughput, CPU, p95 and RSS regressed, and it was withdrawn.

The next replacement retains demand admission while giving compiled definitions
one program-wide symbol owner. It replaces independent object loaders and
repeated function-body emission. Eager compilation and per-root persistent
object caching are not selected.

## Compilation and runtime owners

One compiler-worker session owns the symbol namespace, checked function ABI
registry, stable call stubs, installed function identities and object resources.
Source-function IDs are stable within the immutable checked program. A requested
unit contains its complete supported synchronous call closure. Already installed
functions appear as external declarations; only new bodies are emitted. Function
values encode global source IDs, while unit-local indices select entry wrappers.
Cross-unit calls resolve through stable symbols in the shared namespace.

AOT still emits real relocatable object bytes and loads those objects. The native
and tiered paths continue their existing IR materialization; sharing symbol and
resource ownership does not replace the AOT object pipeline with an IR compiler.
The object target policy remains unchanged for this experiment. There is no new
route selector, runtime cache, prepared path, or hotness policy.

The worker owns copied CFG and all compilation mutation. Runtime completion
installs source-to-entry mappings only with no active backend frames. New symbol
stubs are not exposed to runtime dispatch until object lookup and relocation
complete. Existing installed bodies remain callable during compilation because
no installed entry is replaced. The runtime owner retains object handles; teardown
joins the worker, drains completions, destroys handles, then releases the session.
Loaded code and stubs are shared resources, so surviving handles retain the code
needed for their cross-unit calls.

## Validation and failure

Compilation requires a nonnull live session, unique global source identities,
matching identity/table sizes, an immutable checked-body contract and consistent
checked signatures for reused identities. Null, duplicate and incompatible IDs
fail before publication. IDs from different checked program owners must never be
combined in one session. A failed lookup or relocation removes only the new unit's
resources and poisons further session compilation; previously installed handles
remain valid. Failure before emission leaves the installed definition count
unchanged. Partial entries are not returned to the runtime.

Default host collection behavior and the explicit noncollection contract remain
unchanged. Recursive direct calls resolve through stable stubs after every new
body is materialized. Unsupported/async execution stays on the common checked
scheduler. Full application AOT and portable artifact manifests remain incomplete;
these process-local relocatable units are not a finished warm-artifact product.

## Mature implementation basis

[LLVM ORC](https://llvm.org/docs/ORCv2.html) separates program symbol ownership,
materialization units and resource lifetime. Definitions share a JITDylib while
object units can be compiled and linked independently. ResourceTracker supports
unit-scoped removal. VJ adopts that ownership boundary with its own checked IDs,
worker queue and runtime publication rules. It does not adopt lazy call-through
execution on arbitrary threads or claim portable artifacts from process-local
symbol names.

## Acceptance

Test independent roots sharing a callee, noncontiguous global IDs, exported
function-value identity, recursion, reused definition counts, incompatible ABI,
duplicate/null IDs, prior handles after rejected admission, and code lifetime
after other handles/session release. Keep standalone object emission and linked
runner tests. Validate all five flags, ordinary fixtures, full static rejection
before effects and lifecycle cases. Retain old/new products, compare the unchanged
19-route workload and every startup/runtime metric, and record compilation-thread
CPU and newly published counts separately. Diagnostic job totals are not a speedup
claim; complete-job clocks cannot be subtracted from timed load CPU.
