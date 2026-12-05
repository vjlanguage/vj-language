# C++ source representation qualification

Status: partial product acceptance; five-strategy acceptance and current application performance remain unproven.

## Changes and causal evidence

Canonical source declaration identity and instantiated argument/field graph edges
now determine checked nominal equivalence. Equivalent source records share physical
layouts, including arrays of those records. Contextual conversion requires equal
captured identity and matching representation. Enum aggregate construction packs
one synthetic record payload; matching projects checked fields from its layout.
Semantic struct shorthand now retains arena-owned identifier children and their
bindings, replacing discarded stack bindings.

The isolation capture `cpp-conversion-isolation-2026-10-04` reproduced nested-member
and alias-call failures separately. The subsequent capture
`cpp-source-representation-2026-10-04` passed those isolated executions but rejected
the complete imported fixture because enum record shorthand lacked retained
bindings. That failure remains retained and is not accepted as complete coverage.

## Current ordinary product result

The capture `cpp-source-representation-final-2026-10-04` completed 16 guarded
commands: 15 expected successes and one rejected inline-module run. Three syntax
checks, Release and ASan/UBSan builds, and all six component test executions passed.
The fresh root Native ReleaseFast product passed `nominalEntry.vj`, with the
`NOMINAL_IMPORT_PASS` marker validating imported aliases, nested generic records,
and unit/single/tuple/record enum values. The unchanged inline-module fixture failed
at enum constructor ownership admission. Every command receipt confirms child
reaping and process-group retirement. Pinned source was unchanged through failure.
The pipeline stopped before the other four product builds and remaining product
gates; their results are unknown for this generation.

| Requirement | Evidence and limit |
|---|---|
| Recursive nominal identity and shared layout | Component fixture passes in Release and ASan/UBSan |
| Distinct declaration and applied arguments | Component fixture keeps foreign and different instantiations separate |
| Imported ordinary source execution | Actual Native product emits the complete fixture success marker |
| Inline-module ordinary source execution | Fails; detailed admission diagnosis is in progress |
| Five strategy product acceptance | Incomplete; remaining builds not run in this stopped pipeline |
| Node startup, throughput, p95, CPU and memory ratios | Unknown; no fresh equivalent application measurement |
| Full product cutover | Incomplete; retained frontend/session and remaining public execution surfaces are unqualified |

General and C++ source reviews approved the shorthand persistence delta without
running tests. Arbitrary malformed AST acceptance is not established. External
SDK, compiler, vendor and dynamic-library closure remains unsealed. No Rust/Cargo
source change is part of this work. No performance improvement is inferred from
functional acceptance.

## Next boundary

The follow-up `cpp-inline-enum-owner-diagnostic-2026-10-04` rebuilt the actual
Native product and retained the same inline failure with precise diagnostics.
The failed expression is `values::score()` in main: namespace lookup returned its
type without publishing the checked function binding. Call selection ignored
scope bindings, and lowering treated scope values as enum constructors. The
source fix now publishes and consumes the callable identity through ordinary
overload selection. A fresh five-product capture is running in
`cpp-source-scope-callable-2026-10-04`; its results are pending.

Retain the unchanged fixture and repeat ordinary source gates for all five flags. Only
accepted products proceed to fresh equivalent Node application acquisitions.

[Design](vj-cpp-source-representation-owner-2026-10-04.md).
[Retained capture](../plan/evidence/cpp-source-representation-final-2026-10-04/commands.json) (unavailable).

## Latest acquisition state

`cpp-source-scope-callable-2026-10-04` failed compile preflight because the legacy
resolver output parameter is `Symbol**` while scope binding is `const Symbol*`.
It built no product and remains rejected. The corrected source uses a local
mutable resolver output and publishes it into the const checked field.

`cpp-source-scope-callable-qualified-2026-10-04` adds scope bindings to executable
closure discovery, retains bindings on the changed chained namespace branches,
and tests first-class functions, overload selection and nested inline scope calls.
Its three syntax checks, Release and ASan/UBSan component builds, and six component
executions pass; actual product acquisition is still running. Source reviews found
remaining imported static-member and reconstruction paths without binding
publication. General scope parity and full product cutover remain incomplete.

## Terminal product evidence and deeper cause

The qualified capture stopped after the fresh Native product rejected the added
scope fixture: integer overload selection sees only the last boolean signature.
The retained declaration registration overwrites one same-name inline symbol.
Additional checks of that exact binary pass database execution, recursive JSON
execution and top-level invalid-body rejection; the unchanged inline nominal
fixture fails on checked source type kind 16 (`TYPE_UNKNOWN`).

Most critically, `invalid-inline-result.json` records exit zero and a user-visible
`UNEXPECTED_EFFECT` despite an invalid return in an uncalled inline function.
Source inspection confirms no module case in `type_check_decl` and ignored failure
returns in semantic validation. Complete checking is not established for contained
modules. This blocks product acceptance ahead of performance comparison. Remaining
four strategy products were not built in this stopped capture. All recorded
commands retired their process groups; source-at-rejection pins are unchanged.

[Owning-boundary redesign](vj-cpp-inline-module-semantic-owner-2026-10-04.md)
defines a shared declaration/namespace catalogue and complete-before-effects
acceptance. Its implementation is pending; this document does not count the
proposal as a completed correction. The source representation and callable
changes remain partial results, not a full product cutover or Node performance
qualification.
