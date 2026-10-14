# Owned C++ Type Shapes

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented execution-facing shape capture. Complete semantic metadata,
new runtime representations and application performance remain incomplete.

## Problem and selected boundary

All five C++ product strategies share checked source lowering. Its scalar type
codes cannot describe nullable alternatives, recursive values or record fields.
Preserving those edges in IR is necessary but insufficient: an executable
program must not borrow parser or semantic storage for later type decisions.

`CheckedTypeGraph` captures the shape graph into a program-owned table. Nodes
contain owned strings and integer edge IDs, with no semantic or AST pointers.
`CheckedScalarProgramSet` retains the table alongside its executable functions.
Root order is reachable function signatures, supplied host signatures, then
module global types, followed by internal parameter, instruction, result,
operand, call-argument and phi-input types. Roots are deduplicated by source
identity in first-seen order. Internal shapes cannot be inferred solely from
signatures. Optional absent instruction metadata is skipped; executable-value
validation remains the lowering owner's responsibility. The existing execution ABI is unchanged; these IDs are
not yet passed to native code or serialized.

## Mechanism and mature implementation comparison

[Go's compiler type owner](https://go.dev/src/cmd/compile/internal/types/type.go)
retains named identity separately from underlying shape; distinct unnamed type
objects can share a structure. VJ adopts identity preservation during capture,
without merging records merely because their field layouts match. Source IR
identity is mapped to a local integer ID; nominal origin, declaration position
and generic argument edges are copied where the source IR provides them.

IDs are published before child traversal. An iterative worklist handles cycles
and deep graphs without recursively expanding aliases. Temporary pointer maps
are discarded when capture completes. Expected traversal is O(V + E) with
hash-table identity lookup, excluding owned
string copying, with O(V + E) retained storage. This adds compilation memory
and work; no startup benefit is claimed. Specialized layout and artifact
sharing require separate evidence.

## Invariants and failures

- Graph storage belongs to the C++ program; moves preserve IDs and edges.
- Public access is const. Execution must not modify shape nodes.
- Null, Nullable, Union and Void remain distinct.
- Function edges are result followed by parameters; record edges follow field
  order; nullable, pointer and array nodes have one child.
- Nominal argument edges preserve recursive generic references.
- Any/erased shapes, missing children, malformed lists and empty unions reject.
- Capturing shape does not authorize executing it. Existing scalar execution
  gates remain in place until representation and operations are implemented.

This is not the complete checked semantic graph. Function effects, interface
methods, enum payload contracts and other declaration data are not reconstructed
from compiler-only pointers. Full semantic ownership must supply those records
explicitly before such features enter execution. Ordinary source checking still
precedes execution; graph capture is not a substitute for a semantic checker.

## Validation and next boundary

The maintained CMake regression covers recursive union/array/nullable edges,
nominal strings and field ownership, generic edges, moves, missing types,
malformed tables, function edge order, variadic metadata and a 50,000-node
chain. The existing lowering suite checks that program signatures are retained.
It also checks internal primitive roots, rejection of erased instruction-only
metadata, and rejection of missing nonempty operand and call-argument tables.
All five strategy builds and 40 CTest entries passed after this increment;
commands, outputs and implementation hashes are recorded in
`../plan/evidence/cpp-internal-type-capture-2026-09-30.json`.
Commands and outputs are recorded in
`../plan/evidence/cpp-owned-type-shapes-2026-09-30.json`.

Nullable string transport is implemented as described in
`vj-cpp-nullable-reference-layout-2026-09-30.md`; general nullable values and
narrowing remain incomplete. Next, bind graph identities to record layouts,
then implement records, arrays, bytes, capabilities and async application paths
under all strategies. Only the complete equivalent application can establish
startup or sustained performance. Rust implementation and FFI are unchanged.
