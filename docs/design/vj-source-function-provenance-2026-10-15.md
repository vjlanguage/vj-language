# Checked source function provenance

Status: source provenance and catalog closure implemented; monomorphic scoped
gate passed, 2026-10-15. Runtime semantic identity migration remains open.

## Boundary and root cause

The sealed semantic catalog distinguishes manifest packages, while the linker
still conflates a physical table input with a logical package. Exact function
membership cannot be reconstructed from that input or a published display name.
Named instances retain their declaration; function lambdas retain their enclosing
instance; global lambda discovery currently merges several declarations without
retaining their respective owners. Preserve provenance where discovery publishes
it, then require ordinary source publication to bind every lowered function to a
sealed semantic package before executable admission.

Rust compiler instances distinguish a definition from instantiated arguments:
https://doc.rust-lang.org/nightly/nightly-rustc/rustc_middle/ty/struct.Instance.html
LLVM distinguishes global identity/linkage from local numbered identifiers:
https://llvm.org/docs/LangRef.html#identifiers
VJ similarly separates the physical lowered slot from its manifest package and
package-local instance symbol. Deriving a package from a name or cloning complete
tables per package would preserve the wrong boundary. This stage establishes
source provenance and mandatory publication checks; it does not change runtime
relocation identities or the artifact format.

## Invariants, lifetimes and failure

Every source-lowered function slot has exactly one origin declaration and kind:
named instance, lambda, or global initializer. Multiple generic instances and
nested lambdas may share a declaration, but never a lowered slot. Global lambdas
are indexed when their checked declaration contributes discovery results. A
duplicate or missing origin is a publication error, not a name-based recovery.
The admitted graph authenticates declaration ownership; its analyzer must match
one nonexternal module in the sealed semantic catalog. External executable bodies
do not acquire a local owner through source-path guessing.

The source generation retains the graph, checked instances and declaration arenas
under its existing lifetime contract. Origin pointers are generation-local and
are never serialized. The compiler stages dense logical symbols independently
per semantic package, rejects missing/duplicate membership, and commits a complete
immutable binding vector before publishing executable state. Allocation failure
uses existing compilation error handling. No scheduler, GC/root, cancellation,
host-effect, promotion or shutdown contract changes. No callbacks observe a
partially bound source generation. Binding is a compiler-only construction phase;
readers see it only after publication, and it cannot be rebound.

## Acceptance and migration

Retain a baseline producer and ordinary product trace for identical packages.
Verify exact package membership for same-named functions, local and global
lambdas, and global initializer functions. Generic instance coverage remains a
separate failed gate. Validate
their outputs on ordinary source, checked artifact and AOT paths independently.
Run compiler/product ownership checks and product Fast/Safe checks, then review
current source. Trace attribution is a scoped oracle, not runtime-owner proof.

Next, consume the binding vector in linker metadata using explicit physical
storage slots. Migrate component package views, deferred body requests and owner
artifact encoding in the same checked contract. Do not retain implicit old
aggregate identities as permanent adapters. This stage cannot close that gate.
All application performance metrics and Node ratios remain unknown; the complete
replacement gate still prohibits new Node comparisons.

## Findings from the first implementation gate

The standard-library aggregate's old sealed catalog contained only its generated
entry, while executable lowering consumed reserved-module source bodies. Sealing
must first admit the actual checked graph and publish each canonical source or
authenticated external module. This does not add another resolver or reopen a
sealed catalog. Declaration membership uses exact canonical AST identity; analyzer
views alone are not entity identity. The additional graph admission cost is an
unmeasured cost and must eventually share the canonical checked closure boundary.

The first three-package fixture also exposed an installed linked-source failure
for a noncapturing local lambda: materialization rejects capture offset zero for
an empty capture vector. Capture references are bounded ranges, not element
indices. Before publication require start <= extent and count <= extent - start;
an empty range may begin at extent. The local path already checked this invariant;
the linked path now applies it too. Resource ownership, relocation bases and atomic publication
remain the existing generation contract. No fallback or alternate selector is
introduced. Verify zero-capture source/artifact/AOT and existing positive nested
capture workloads after rebuilding; preserve every failed acquisition.

Generic calls failed in both the retained baseline producer and the current
producer before source-function publication. Existing genericTwoInstances.vj also
fails on the current producer. Retain those inputs and diagnostics as an open
semantic correctness gap. The successful provenance matrix must explicitly state
that it covers monomorphic instances, not generic admission.

## Current evidence and limits

Evidence: docs/plan/evidence/source-function-provenance-20261014T235155Z/.
The final oracle authenticates 17 source slots across app/blue/red: seven named
monomorphic instances, six lambdas and four global initializers. It checks exact
canonical declaration source/name/offset, logical package identity, package-local
symbol sequence and kind. Identical input repeats the mapping. Ordinary source,
checked artifact and AOT output checks pass; traces establish artifact loading
and AOT native-image decoding. The source-only catalog is not serialized by the
old owner codec, so these results do not prove runtime semantic owner migration.

Guarded product build, compiler/product owner, shared capture, function references,
v4 freshness mutation oracle, invalidation and product Fast/Safe checks pass.
C++ and Python reviews have no scoped blockers; static analyzers were unavailable.
Optimized publication now carries the immutable catalog and source lifetime owner
in code, but no independent catalog-retention oracle passed in this cohort.
Methods/nested module provenance, allocation failure, cross-platform behavior and
the failed generic matrix remain open. Command durations are diagnostics only.
The extra graph admission and provenance bookkeeping cost is unmeasured.

The existing component metadata, source-unit lookup and artifact owner codec still
use aggregate logical identities. Next decouple explicit physical storage slots
from semantic function identities across linking, package views, deferred jobs and
serialization; share physical tables instead of cloning them per semantic package.
