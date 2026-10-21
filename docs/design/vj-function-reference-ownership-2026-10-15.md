# Explicit package ownership for function references

Status: recorded before implementation, 2026-10-15.

Baseline producer and scoped source are retained in function-value-ownership
evidence. Active product regression reproduces a three-package closure rejection:
FUNCTION_ID external token0 is interpreted only with exactly two packages.
Deferred function values instead scan equal local symbols and compare signatures;
same-shaped functions do not establish owner identity. This correctness defect
blocks general semantic package acceptance regardless of timings. Existing Blog
instrumented attribution remains historical after any runtime change.

Compare offset inference across package order, signature matching, or explicit
package/symbol relocation records. Choose explicit identities. Direct calls and
function-value constants carry a reference kind, caller instruction, stable
CheckedFunctionId target, target-local canonical signature and async shape.
Linking authenticates the identity, resolves its component slot and validates
the canonical function value type; no package-count or signature-owner fallback.
Compiler-local external tokens may exist while checked source is unbound, but
can only be resolved by the exact admitted dependency closure identity map.
They never authorize an executable function or survive linked publication.

LLVM JITLink uses explicit symbol targets and typed relocation edges rather than
inferring the symbol from the address or signature. VJ applies that principle
to semantic package identities, not native object-file compatibility.
https://llvm.org/docs/JITLink.html

Contract: one VJLK4 metadata layout for one or multiple packages; one typed
reference row per caller/instruction; reject unknown kinds, nonboolean async,
nonzero reserved flags, invalid counts/identity/shape and old VJLK1–3. Outer
execution format remains14; semantic interface schema remains independent.
Codec collects complete canonical body references without materializing a
second runtime authority. Rewrites rebuild reference instruction identities.

Lifetime/concurrency: immutable source/dependency generations pin compiler
bindings and closure identities. Source lazy lowering authenticates bindings
before canonical body publication; image uses complete persisted references.
Runtime reads only resolved canonical function indices and existing closure
identity validation. No values, GC/root, scheduler, effects, cancel, shutdown
or native fallback boundary changes. Metadata/index publication remains strong
on allocation failure; unresolved/ambiguous reference fails before execution.

Migration: replace two-package eager inference; publish function-value metadata
from compiler and optimized bodies; unify strict codec; validate imported
function-value capabilities at image/component admission; replace deferred owner
guessing with exact compiler binding identity. No compatibility decoder retained.

Acceptance: red three-package regression; same-signature different-owner targets,
package permutations, mismatched kind/signature/result, missing/duplicate targets,
unknown flags/old codec versions/truncation/trailing data, OOM/retry and wrong
relocation image admission; current source/artifact/AOT semantics and invalidation.
Run product/GC Fast/Safe, C++ review and ordinary product/compiler/middleware/GA;
fresh five Blog lanes, four capture lanes, JWT/SQL and worker. Record actual
covered scope and unfinished gaps; no Node comparison or completion percentage.

Disposition: core package/linking correctness for backend/automation and agent
repair. Quantitative performance impact remains unknown; canonical physical table
storage and broad generation concurrency remain separate unfinished gates.

Publication refinement (recorded before the follow-up implementation):
The first review identified a source-generation reuse defect: deferred body
publication precedes component-only reference proof publication. Publish one
immutable body/reference record in the source transaction instead. Prepare
references at exact relocation, before the canonical commit; component activation
retains the record rather than reconstructing references. Freeze holds source
body and type-fact locks in publisher order while reading the generation catalog.
No callbacks or lowering run under this read guard. Test a second component,
concurrent freeze/publication, and reference/body allocation rollback.

Registry refinement: a compiler job retains its private lowering payload and
resource pool. The canonical source publication is its relocated projection.
A later freeze reuses an existing current-generation compiler publication and
does not register the projection as another compiler result. An active test
performs registry-backed demand and canonical activation before second freeze.
Supplemental reference catalogs also validate exact instruction order, kind,
caller/target, signature, async and argument shape on activation and reuse.

Generation refinement: published_result authenticates the expected package
generation and retains the existing compiler body/resources under one registry
mutex. Freeze rejects stale source generations before taking the reuse path.
The active regression advances the generation, publishes the same function ID
in the new generation, and rejects freeze of the old source owner.

Implementation status: implemented and scoped verification passed. Product/GC
Fast/Safe, ordinary compiler/middleware/invalidation/Blog GA and fresh five-round
Blog/capture/function-reference acquisitions pass. Complete replacement and
performance acceptance remain unknown. Evidence and limitations are recorded
in the continuation ledger and function-value-ownership cohort.
