# C++ nominal declaration ownership: partial product qualification

Status: declaration provenance is implemented; full product acceptance is incomplete.
Rust/Cargo were not modified. This is correctness and integration evidence, not
an application performance result.

## Implemented boundary

Semantic record and enum descriptors retain their canonical AST declaration.
Local/imported builders and generic substitution/instantiation preserve it.
The admitted source graph indexes export-contained and inline-module declarations
iteratively, rejecting duplicate or cyclic containment. Captured nominal origins
include the exact enum descriptor and synthetic payload alternative. Ordinary
source lowering authenticates these borrowed origins before runtime binding;
owned executable metadata does not retain these pointers.

Two source reviews accepted the ownership and lifetime changes. The first product
build exposed a global declaration versus namespaced definition mismatch in the
new setter. Its correction aligns the interface with `vj::semantic` and preserves
the type implementation's macro/include boundary. Rejected evidence is retained.

## Current evidence

[Build and component acquisition](../plan/evidence/cpp-nominal-ownership-linked-2026-10-04/commands.json) (unavailable)
contains 12 successful guarded commands: three implementation syntax checks,
two configurations, two component builds, four test executions and one actual
Native ReleaseFast product build. The two component fixtures pass in Release
and ASan/UBSan. All owned children were reaped and groups retired.

The acquisition pins 10,511 source/build files, including 3,429 Rust/Cargo files
in its scanned scopes; none changed during the build. Selected files are copied
and independently hash-matched. This does not seal the entire external SDK,
toolchain and vendor dependency closure. Integration fixture edits after the
build have separate byte copies and identities in the product-check acquisition.

[Ordinary product checks](../plan/evidence/cpp-nominal-ownership-product-checks-2026-10-04/product-checks.json) (unavailable)
use the actual `bin/vj` and `vj run <source>` without prepared artifacts or a
lowering fallback. Four of six checks pass:

| Check | Result |
|---|---|
| Build identity | Native/eager ReleaseFast identity confirmed |
| Database writes, transaction rollback/commit and close | Pass; required output marker present |
| Recursive JSON nominal graph | Source admission and execution pass; no numeric return-value assertion |
| Invalid uncalled body | Rejected before the effect marker |
| Imported generic alias, nested generic and enum forms | Rejected during checked conversion lowering |
| Inline-module record and multi-field enum | Rejected during enum construction lowering |

The initial fixture used legacy prelude `assert`/`println`, which the selected
executable closure could not bind. Those fixture bytes and failures are retained.
Final fixtures use ordinary `std.io` output and explicit value checks. Their
success markers are absent in the failing cases, so no functional pass is claimed.
The CLI currently returns zero for the existing JSON fixture's `main` result of
42; the first harness incorrectly expected process status 42. The corrected
check establishes execution only, not a numeric return contract.

## Confirmed remaining lowering gaps

[Three focused reproductions](../plan/evidence/cpp-nominal-ownership-product-checks-2026-10-04/reproductions/results.json) (unavailable)
retain exact source, commands and process ownership:

- Imported generic alias/nested instantiation fails independently with
  `direct CFG checked conversion representation is not implemented`.
- Imported single-payload enum passes.
- Imported tuple enum fails independently with
  `direct CFG enum constructor lacks its checked owner or supported payload`.

`construct_variant` explicitly rejects struct variants and tuple payload counts
above one. The runtime variant helper accepts a tag with at most one payload;
the checked type graph already represents larger payloads as synthetic records.
The direct producer does not consume those record bindings or project their
fields during pattern matching. Removing its guard would violate runtime arity.

The generic reproduction confirms an unsupported checked conversion, but does
not yet prove whether canonical type equivalence, aggregate layout duplication,
or a required representation-changing conversion causes that record. Keep that
cost and identity attribution unresolved until the source/target conversion and
bound graph identities are inspected.

## Remaining acceptance

Implement the common lowered-type/payload contract, rerun these unchanged
functional scenarios, then qualify all five selected products and repeat real
Node comparisons. Stable session-issued nominal tokens, retained frontend
ownership and full interactive/debug product cutover remain incomplete. Current
startup, throughput, p95, CPU and memory ratios are unknown for this generation;
older comparative results are not transferred.
