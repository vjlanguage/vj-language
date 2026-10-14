# Accepted layout authority for retained C++ code

Status: implemented authority contract with all five selected backend component
gates and Typed ASan/UBSan gates passing.
[Qualification results](vj-cpp-accepted-layout-authority-results-2026-10-04.md).
No performance or full product integration claim follows.

## Boundary and invariants

A `ProgramInstance` authenticates every global append as the exact direct
successor of its current immutable layout. It retains the identity of each layout
actually committed to that instance. Equal types, file names or slot counts
do not authenticate code. The initial layout is admitted at instance creation.
Prepared successors remain absent from execution authority until commit.

Keep `matches` as exact current-layout identity. Add `accepts_code_layout` for
execution boundaries: arenas must match, no global preparation may be active,
and the code's pinned layout must be current or a recorded accepted layout.
The ordinary current-layout case uses direct pointer comparison. Older layouts
use a pointer-keyed ordered map retaining shared owners, preventing address reuse.
A later instance created directly from an expanded layout does not inherit its
ancestor's execution authority. Sibling, skipped, foreign and abandoned revisions
remain rejected.

The global preparation lease privately allocates the map entry and reserves
slots; abandonment clears the lease without publishing authority or slots. Commit
merges the prepared map node, appends reserved slots, publishes layout and releases
the guard without allocation or callbacks. Layout owners stay pinned for the
instance lifetime. Metadata cost is one retained entry per accepted revision plus
shared immutable radix paths; reclaiming obsolete revisions is a later design
that must account for pinned code and tasks. No entire-prefix copying is introduced.

## Execution and failure

Typed execution creation and stepping, scheduler drive preflight, selected
strategy dispatch, compiled native program
entry and native context helpers use explicit code-layout authority. Native global
access validates the slot against the pinned code layout before accessing mutable
state. Root chains may contain different accepted code revisions of the same
instance and arenas; each frame remains independently authenticated, and all
current managed globals are collected once. Invalid frame or layout authority
fails before host effects. Existing exact code-pointer/source binding remains
unchanged.

Idle execution/scheduler borrow APIs expose the same state owner for product
submission staging. A cached borrow must not be used while code or the scheduler
is driving; this is an explicit owner precondition. Pending-layout rejection
precedes output writes and scheduler collection/queue mutation so it remains
retryable after abandonment or commit.

Owners remain serialized. The instance must not move while a global lease is
active. This work does not prepare a new typed program layout, compile new code
against newly admitted globals, or authenticate frontend declarations. Those
remain requirements of the common product submission transaction.

## Mature implementation comparison

LLVM [ORC resource management](https://llvm.org/docs/ORCv2.html) uses explicit
`ResourceTracker` ownership to group JIT resources and remove a selected module's
resources. The mechanism addresses code/resource lifetime; it does not authenticate
VJ mutable-state layouts. The selected VJ design retains both code owners and
accepted layout owners explicitly. Layout authority remains a runtime contract,
independent of the compiler provider's resource tracker. Cost: retained metadata
until pinned code and tasks can safely retire. The verified implication must be
old-code execution after committed state growth, not an assumption from ORC alone.

Go's [plugin contract](https://go.dev/pkg/plugin/?m=old) requires compatible
compiler settings and common dependency source to avoid incompatible loaded code.
This supports treating compatibility as authenticated ownership/provenance rather
than coincident names or shapes. VJ does not copy Go's plugin format or claim its
requirements prove a VJ layout chain. VJ acceptance instead records actual direct
layout commitments within one instance and keeps external artifact authentication
as a separate, unfinished boundary.

## Acceptance

Require lineage/arena rejection, absence of candidate authority, rollback at every
current scalar-new preparation position, allocation-free commit interception,
retained old code after committed expansion, rejection of code not accepted by a
newly created instance, mixed accepted root frames, and code-version global bounds.
Run ordinary and sanitizer component tests, then relevant actual selected backend
tests. Do not transfer earlier five-strategy results to these changed sources.

Backend/automation value: retain accepted code while adding state without allowing
unrelated code layouts. Agent value: exact state matching and accepted code matching
are explicit distinct contracts. Placement: runtime and selected execution
boundaries. Complexity cost: pinned revision metadata and one staged map entry.
Rust and standard-library redesign remain outside this work.
