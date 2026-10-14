# C++ Source Conversion Contract and Test Ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: measured correctness gap; replacement contract proposed.
No conversion implementation or performance benefit is claimed by this record.

## Verified gap

All five retained C++ products accept the semantic analysis of
`tests/integration/scalarSourceContract.vj`, then reject `let wrapped: int? = value`
in `CheckedExpressionCfg::statement`: declaration admission requires exact
`type_equal(initializer->inferred_type, binding->type)`. An implicit conversion
accepted by the semantic owner has not been expressed in executable lowering.
The failure precedes execution and is independent of the selected backend.

The producer already implements optional runtime operations and nullable storage.
Those mechanisms do not supply a general checked conversion contract. Identifier
loads also require storage and inferred expression ABI types to agree; source
narrowing must retain storage identity and a checked conversion rather than
pretending the stored value has changed representation. The latter is a source
finding, not an executed failure beyond the first declaration.

This explains the reproduced nullable admission failure. It does not quantify
startup or request CPU, explain the remaining Node gap, or invalidate the scoped
public-read results. Full-language correctness remains incomplete.

## Test ownership restored

The historical `cpp_checked_scalar_lowering_test.cpp` owns hand-built IR-to-CFG
validation. It no longer calls the source product entry API with `IRModule*`.
Its nullable and boolean fixtures execute the lowered CFG through the shared
interpreter, with RAII program lifetime, owner arena validation, and the production
optional runtime. Collection before optional calls uses published SSA roots.
Malformed nullable types, absent unwrap failure, zero, 42 and both signed integer
boundaries remain asserted. ASan/UBSan compilation and execution pass.

The ordinary-source contract remains a failing regression on all five strategies;
it is retained rather than weakened to fit the implementation. Missing `main`
rejects on all five. An uncalled function returning string where int is required
rejects during semantic analysis before the main effect marker on all five.
These are separate acceptance results, not a passing source nullable suite.
The removed IR-backed named-entry assertions do not become source named-entry
coverage: ordinary main admission/absence is covered, arbitrary source entry-name
API selection is still uncovered. The unit's shared interpreter is not a test of
all five selected native execution engines.

## Mature implementation mechanism

[Rust compiler coercions](https://rustc-dev-guide.rust-lang.org/hir-typeck/coercions.html)
separate type-checking decisions at coercion sites from explicit operations during
MIR construction. The transferable idea is that the semantic owner decides the
conversion and lowering consumes that checked decision. This does not import
Rust's language semantics, require Rust implementation code, or require another
full intermediate program representation in VJ.

## Proposed replacement boundary

One compilation session owns a compact, typed conversion record attached to a
checked expression/use site. Record the source type, required type, conversion
kind, source span and any flow proof. The semantic checker is the sole authority
for admissibility. CFG generation must consume the recorded conversion; it must
not independently invent assignability, infer a proof from a nullable flag, or
rerun a second semantic traversal.

Initial kinds are identity, optional absent, optional present injection and
checked narrowed extraction. Additional kinds require explicit design and tests.
Assignment expressions preserve the returned value's semantics independently of
the target storage conversion. References and arrays preserve current owned-copy
and COW rules; a conversion is not authority to borrow or move a mutable alias.

Every typed boundary needs the same mechanism: global/local initialization,
assignment, function arguments/defaults, return, record/array elements, branch
merges and captured/resumed values. Identifier loads use canonical storage types,
then the checked adjustment produces the expression type. Narrowing proofs must
be associated with the checked use and invalidated by mutations/suspension as
required by source semantics. Do not emit an unconditional extraction merely
because two ABI types differ.

## Lifetime, failures and migration

Records borrow session-owned canonical types and remain valid until checked CFG
and diagnostic metadata have been captured. Runtime optional boxes and roots
remain owned by ValueStore and scheduler; no new heap owner or collector is
introduced. Evaluation occurs once in source order. Allocation failures and
invalid representations propagate through the existing host failure path.
Absent extraction fails; injection preserves all signed payload bits.

Inventory the semantic owner's accepted conversions first. Add checked metadata
at the owning decision, then replace boundary-specific equality rejection with
consumption of that metadata. Remove duplicated conversion inference only after
its consumers have migrated. No IR adapter or backend-specific nullable path is
allowed. Unsupported conversion kinds reject explicitly before effects.

## Acceptance

The retained scalar source contract must pass through ordinary `vj run` for all
five flags. Add conversion cases at each boundary, nullable null/present/bool/
integer extremes, narrowing after mutation, assignment results, source-order
side effects, async resumption, alias/COW isolation and GC roots. Invalid uncalled
bodies must still reject before main. Add named-source-entry API coverage at its
actual owner if that API remains supported. Run focused sanitizer checks and
then equivalent public-read benchmarks against retained controls. Report any
startup, CPU or memory cost of conversion metadata; benefit is currently unknown.

## Evidence

[Source qualification](../plan/evidence/cpp-source-test-owner-2026-10-02/source-acceptance.json)
records all fifteen ordinary runs, frozen fixture/binary hashes and full output.
[Sanitizer commands](../plan/evidence/cpp-source-test-owner-2026-10-02/sanitizer-validation.json)
record the restored unit build and execution. Prior evidence archives are immutable.
