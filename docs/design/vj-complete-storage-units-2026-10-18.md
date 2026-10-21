# Complete checked storage units

Status: complete-unit construction, wire transport, selection and checked-program
retention implemented and verified in ReleaseFast/ReleaseSafe. Ordinary artifact
capture/restoration and graph-provider composition are pending. Full package
acceptance remains failed. This work supplies ownership data for the replacement
artifact boundary; it does not create an alternative execution strategy.

## Evidence and root cause

The graph-provider acquisition retains the ordinary interface consumer failure:
`docs/plan/evidence/graph-providers-20261017T184851Z/provider-cli-v12/interface-source.json`.
The loader finds overlapping function identities across flattened providers and
rejects them. Runtime globals and initializers cannot safely be deduplicated from
function identity alone. `CheckedSourceProgram` retains leaf storage in memory;
artifact v16 writes only the complete merged tables and a 40-byte storage proof.
Decoded artifacts have no independently reusable leaf storage capability.

Original compiler leaves may still contain lazy placeholders after their linked
parent publishes bodies. Optimized generations also change instructions and
reference positions. Serializing raw source leaves or assigning optimized bodies
to baseline slices is therefore not a valid shortcut.

## Designs compared

1. Drop repeated functions: rejected; globals, initializers, captures, literals
   and graph-relative references remain ambiguous.
2. Pick the larger provider: rejected; set inclusion of functions proves neither
   equal data ownership nor equal generations.
3. Preserve whole immutable relocatable storage units: selected. A unit includes
   all tables, exact ordered body identities and outgoing logical references.
   Units are construction data; the existing linker and checked publication
   boundary remain the sole execution admission path.

LLVM's [LTO design](https://llvm.org/docs/LinkTimeOptimization.html) preserves
linker symbol decisions through optimization. LLVM's
[COMDAT contract](https://llvm.org/docs/LangRef.html#comdats) treats associated
objects as groups with explicit selection rules. VJ applies the group principle
to complete checked storage and uses strict content equality for selection;
it does not adopt permissive symbol-only selection.

## Boundaries and invariants

- A complete storage unit owns function tables, global descriptors and types,
  initialization order, capture descriptors and types, literals, host anchors,
  entry slot and the complete local checked type graph.
- Ordered logical body IDs cover every function exactly once. External numeric
  tokens are transport only; every direct/function-value reference has an exact
  logical caller, target, instruction position, argument count and async shape.
- One immutable unit retains its complete bounded wire bytes. Exact equality
  includes ordered IDs and reference targets, not just a digest or body set.
- Equal whole units share one physical placement. Partially overlapping or
  conflicting units fail before any executable publication. No duplicate global
  or initializer may survive that decision.
- Relocation signature words are resolved in the selected target unit's local
  type domain at link time, never copied from an unrelated flattened domain.
- A catalog is construction data, not an execution permit. Its link result must
  pass the existing complete checked-program admission before runtime use.
- All construction and selection are private transactions. Inputs are immutable
  owned snapshots, with no borrowed AST, filesystem handle, runtime heap value,
  native pointer or mutable caller table retained. Readers may share units;
  mutation is not supported. Failure leaves all input catalogs unchanged.
- Bounded structural transport must permit unresolved external function tokens;
  complete program admission belongs after exact closure linking. The existing
  table codec already performs bounded structural/CFG transport checks; no
  separate unresolved-reference encoder is required. Library-unit encoding uses
  the same serializer and all function/type/CFG checks, while product encoding
  additionally requires a zero-argument, closure-free entry. A library may contain
  only parameterized functions and cannot inherit the product launch ABI.

## Implementation and migration

First reuse bounded table transport and implement a complete-unit catalog,
then prove complete-unit wire restoration, sharing and conflicting-generation rejection with executable stateful
fixtures. The next required integration is canonical unit capture after body
publication, persistence through the artifact envelope, authenticated restoration,
and graph-provider composition from those units. Optimized/AOT images must retain
the canonical unit generation without relabeling optimized instruction offsets.
Only after source/program/AOT and invalidation gates pass can the flat-only
artifact owner be retired. No permanent adapter or compatibility format is planned.

This first implementation step does not claim artifact integration, complete
package identity stability, format migration, startup improvement or gate closure.
The expected benefit is correct shared data placement; its magnitude is unknown.

## Acceptance

- Shared mutable globals and their initializer run once across repeated complete
  units; execution observes successive values rather than separate copies.
- Nonzero global/capture/literal/function placement is preserved by the existing
  linker and admission checks.
- Changed data, initializer order, literals, references, type graphs or body
  identity layout cannot silently select an earlier unit.
- Unknown targets, incomplete/mismatched reference catalogs, partial overlap,
  invalid bounded wire data and missing identities reject before execution.
- Input lifetime ends before linked execution without invalidating the result.
- Full existing package and lifecycle gates remain mandatory. No Node comparison
  is authorized by this scoped subsystem acceptance.


## Verified foundation and product disposition

The final Fast/Safe acquisition is retained under
`docs/plan/evidence/storage-units-20261017T192103Z/` (`unit-fast-v6` and
`unit-safe-v6`). Three candidate handles select two complete units. Linked tables
contain three globals, one initializer, two capture rows and two literals with
nonzero placement bases. Baseline and optimized generations both observe102 then
103 after caller-owned construction data leaves scope. The selected immutable
catalog is retained by the checked program and shared unchanged by optimization;
units have no program back-reference. VSU1 restores all unit data and logical
references, including a parameterized-only library. Corrupt/truncated/count,
reserved, nested-limit, missing-reference, lazy-body, partial-overlap and conflicting
generation controls reject as applicable before execution.

Backend/automation benefit: independently distributed packages can eventually
share mutable state and initialization without duplicate runtime owners. Agent
verification benefit: one complete unit has exact owned bytes, IDs and references,
with explicit conflict errors and retained negative controls. Placement is the
compiler/checked artifact core, since every tier consumes the same linked program;
no standard-library or public VJ API expansion is needed. Complexity cost is an
immutable construction catalog and bounded wire framing plus full existing
admission, not a second runtime. Extra construction memory/cost is unmeasured.

Initial failed acquisitions remain archived. Invalid call operands and assumptions
about low-level unresolved-reference admission were fixture/design mistakes,
not repaired product defects. The unneeded unresolved-reference encoder was
removed. Review required explicit lazy-body rejection, stronger lifetime/partial
intersection tests and symmetric nested-limit enforcement; all are addressed.
Product entry ABI and library unit ABI share serialization without conflating
launchability with callable storage. Original package failure remains mandatory.
