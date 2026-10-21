# Executable generic type roots

Status: implemented and scoped generic source/artifact/AOT gates passed; full replacement acceptance remains open.

## Boundary and comparison

The preceding optional-edge repair lets checked generic calls reach executable
publication. The call checker already constructs a non-generic concrete signature.
However, semantic body roots retain types of static callee expressions (declaration
templates), and source publication appends all type-substitution memoized results,
including the generic declaration signature used to construct an instance.
Neither is a runtime value/type root. The executable type graph correctly rejects
these templates. Keep its complete-instantiation guard.

Rust's Instance separates a generic definition and ordered arguments from the
concrete types consumed during code generation:
https://doc.rust-lang.org/nightly/nightly-rustc/rustc_middle/ty/instance/struct.Instance.html
LLVM's frontend tutorial emits a function call from its concrete function contract
and argument values, separately from the declaration/prototype representation:
https://llvm.org/docs/tutorial/MyFirstLanguageFrontend/LangImpl03.html
VJ applies that distinction to its existing sealed semantic facts and instance
views. Globally erasing binder metadata in general substitution would corrupt
nested generic scopes. Filtering every generic type in the graph would hide
invalid executable values. Exporting a cache as a root list confuses compiler
working storage with the checked program's contract.

## Invariants and ownership

Finalize execution metadata once from authenticated semantic facts, with the same
routine for function bodies and global initializers. Early semantic roots are
construction state, not final execution roots. Direct static callees whose checked
call topology has no callee operand contribute the checked call signature and
arguments; their declaration template is not a separate executable value. Receiver
and indirect callees remain operands. Genuine function values remain authenticated
callable uses and require their own complete concrete instantiation.

Return contracts, checked formals, expression results, conversions, variable and
pattern bindings, lambda signatures/formals/captures remain roots. All concrete
aggregate child types are reached through those roots. Definition-owned substitution
memoization remains private compiler storage; do not append its entire contents to
the executable graph. Concrete function instance signatures remain explicit roots.
No AST body traversal, new fact cache or alternate selector is introduced.

Semantic facts and source pointers remain borrowed from the admitted source owner.
Finalized summaries are immutable after their semantic certificate. Each execution
instance retains its type/reference view; no callee argument inference from another
site is permitted. Failure remains a compiler failure before user effects. Runtime
values, roots/GC, tiers, scheduler, host effects, cancellation and shutdown do not
change. Global static calls use the same authenticated summary call contract before
callable-value discovery. Global generic calls and multi-instance generic callers
are required checks, not assumed support.

## Migration and acceptance

Retain the failing installed producer, exact ordinary-source diagnostic and inputs.
Replace summary finalization at the semantic owner, retire memoized-type root export,
and retain checked call publication. Verify ordinary generic int/string calls,
generic captures, nested arrays, finite recursion, phantom arguments, explicit
arguments, generic-to-generic forwarding, independent function values and global
initializers. Preserve required-edge and unresolved-generic rejection. Run exact
validated source, checked artifact and AOT lanes, plus monomorphic package provenance
and maintained Fast/Safe product gates. Instance-specific reference cache conflicts
must be fixed at their owner if exposed; never weaken the checked conflict guard.

This correctness change is not a scored performance result. Source-cold/artifact
startup, ready/response time, sustained throughput, p95, CPU, memory and all Node
ratios remain unknown. The complete replacement gate is still required before any
new Node comparison. The full goal remains active.

## Instance snapshot boundary exposed by root repair

The root repair admits ordinary scalar generics, finite recursion and phantom
arguments. Nested arrays and closures then expose snapshot resolution of already
materialized concrete output nodes: the snapshot only memoizes original-to-output
edges, so a second resolution of an output fails. Materialized output roots must
be identity entries in the same instance memo. A frozen snapshot still rejects an
unseen source node rather than reopening substitution. This is idempotent lookup,
not an additional root list or eligibility cache.

Generic forwarding exposes a separate owner conflict: instance references were
written into a template-wide body summary and reused for another specialization.
Retire that mutation and its structure index. Keep the semantic typed body shared
and immutable; CFG lowering consumes the exact reference from the instance's
existing frozen view. Concrete call references remain required and checked against
the sealed declaration and signature. This avoids a second per-instance body cache
or copying the semantic body solely to patch identities. No conflict may be cleared
and treated as successful publication. Check int/string forwarding in both
specialization orders, capture signatures and nested aggregates.

## Scoped acceptance and limits

Evidence: `docs/plan/evidence/executable-generic-roots-20261015T003238Z/`.
Ten pinned cases pass exact status/output validation in two ordinary source runs,
one checked artifact run and one AOT run per case. This includes captures, nested
arrays, finite recursion, phantom arguments, global calls, both int/string forwarding
orders, independent concrete function values and three packages. The package case
has exact 17 source declaration/kind/local-order bindings. A standalone generic
function value without concrete arguments fails before user output. The maintained
Fast/Safe product suites, compiler/product owner gates and monomorphic provenance
regression pass. Scoped C++/Python review blockers were fixed and re-reviewed.

Capture loads resolve their instance type before canonical anchor lookup. The
snapshot regression proves idempotent concrete outputs, rejects unseen source
nodes after freeze, and checks the concrete argument capture boundary rejects
symbolic overlap before instance construction. Direct construction of an execution
type view requires that boundary; it is not a symbolic substitution API.

These results do not prove all generic method/constraint/alias programs, runtime
package partitioning, all allocation/concurrency schedules or the complete Blog/
Express replacement gate. Scored metrics and Node ratios remain unknown. Intermediate
failed builds, failed closure/call cases and the initial incomplete Python provenance
oracle are retained and excluded from final acceptance. No Node comparison ran.
