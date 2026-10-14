# Immutable Program State Layout Ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: first ownership component implemented and accepted.
C++ only. Native program-state entry integration remains the next component.

The canonical execution-state contract requires an immutable program identity and
isolated mutable instances. This component moves global types from each mutable
slot and the typed owner into one immutable ProgramStateLayout. The compiled
program and all its instances share an owning reference to exactly that object.
Independent layouts with identical types remain different program state owners.
No layout identity is serialized or inferred from slot count or arena number.

The layout factory validates types before publication and exposes no mutable type
table. ProgramInstance creation requires a non-null layout and exact initial-table
lengths; it validates initial runtime values against its two arena identities.
Global load/store consult the layout. Each instance owns independent values and
initialization bits. Sharing a layout does not share mutable global values.

Before body materialization or child execution, shared state must match the
compiled program's layout identity and both arenas. Reject mismatch without
mutating prior state or running a materializer. The identity reference remains
live for the instance lifetime; a compiled program still must outlive all borrowed
executions, because function bodies are owned by that program. No process-global
registry, alternate selector or legacy constructor adapter is introduced.

Replace the ProgramInstance constructor contract and all C++ callers. Remove
TypedSlotProgram's duplicate global type vector and per-slot type copies; build
the immutable layout once from validated descriptors. C ABI signatures/layouts,
Rust, native admission, captures and resumption policy do not change in this
component. The native dispatcher still requires later canonical owner integration;
this component alone does not make native globals safe or complete AOT.

Acceptance: null layout, invalid descriptor, same-layout isolated instances,
identical-types foreign layout rejection, each wrong arena, empty-layout identity,
initialized/managed globals, failed store preservation, shared child Tasks and
collection/lifecycle checks. Rebuild all five flags and qualify ordinary modules,
uncalled-body rejection and the same fixed Node workload. No performance gain is
predicted from this ownership prerequisite; publish measured regressions.

## First candidate and root enumeration revision

The first candidate passes component and product correctness but the retained
ten-pair typed-slot control records throughput ratio 0.993036 and p95 ratio
1.006226 against the previous host-registration product. Keep this negative
result; the root of the small measured regression is not yet proven.

In the first candidate, global root enumeration dereferenced immutable layout
types per slot. Initialized values have already passed type and arena
validation at creation/store. Their runtime tags authoritatively identify heap,
Task and function roots. The final revision consumes those tags directly,
while load/store still validate against the immutable declared type. This removes
a metadata reread without removing roots or adding a second type table. Initialized/uninitialized managed values, nulls, Task roots and callable roots
passed component checks before the repeated controlled product comparison. The
completed direct first/final control is inconclusive; no causal performance
correction is established. See the linked final result below.

## Mature mechanism and applicability

[Lua 5.4 GC source](https://www.lua.org/source/5.4/lgc.c.html) uses collectable
value tags when marking values (`valiswhite`, `markvalue`). The useful mechanism
is authoritative runtime value shape for root traversal, separate from static
language type checking. VJ initialized globals already validate both type and
arena on creation/store, so their tags can classify heap and Task roots while
function roots retain separate capture traversal. The cost is preserving tag
validity at every mutation boundary. This does not select Lua's collector,
weak-table semantics or object representation for VJ.

## Component acceptance

See the [five-strategy result](vj-cpp-program-state-layout-five-result-2026-10-02.md).
No net speedup or causal root-enumeration correction is established. The first
negative candidate is retained. Native state entry integration remains next.
