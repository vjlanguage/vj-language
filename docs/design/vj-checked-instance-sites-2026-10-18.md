# Checked instance use-site ownership

Date: 2026-10-18. Status: implementation and qualification pending.

## Boundary and root cause

Portable checked bodies and their exact declaration/type/binding references are
still missing from ordinary package transport. The six portable consumers remain
required failures. The concrete instance collector currently keys references by
AST expression address and recovers first-class callable signatures from syntax.
Its separate callable-use type map duplicates the concrete reference signature.
This is not an admissible use-site contract for decoded bodies.

The isolated baseline adds a nongeneric first-class callable to the ordinary
checked generic fixture, then destroys syntax binding/type fields after semantic
publication, before instance collection. Checked body facts remain intact. The
old collector must fail before a root repair receives credit.

## Design decision and invariants

Use the already sealed body-local expression index, scoped to one immutable
checked body retained by the instance view. A bare integer without body ownership
is insufficient: unrelated bodies can have identical index ranges. Do not hash
names or source offsets, manufacture AST identities, or add a restored-body
adapter. The source collector and CFG producer use the same indexed API.

An instance view binds exactly one body. Binding another body, an out-of-range
use, a conflicting declaration/placement/signature, or publication after a
lowering snapshot fails closed. Valid duplicate publication is idempotent before
freeze. Callable signatures come from the admitted expression/structure type or
the concrete reference signature, never AST bindings/inferred types. A snapshot
retains the body and the complete indexed reference map. Placement may change
only concrete target placement; use indices and semantic signature/declaration
facts remain unchanged. Remove the redundant callable-use map and AST-keyed API.

The Rust MIR model uses body-local indexed locals and blocks with explicit types:
<https://rustc-dev-guide.rust-lang.org/mir/index.html>. The comparison favors a
body-scoped index over source-pointer identity or name-based reconstruction. This
change implements only that ownership principle, not complete MIR portability.

## Lifetime, concurrency and failure

The view retains shared ownership of its immutable body. Type, binding and
declaration identities still borrow the admitted source/package generation;
existing generation owners must outlive execution and lazy lowering. No source
arena may be released on the strength of this change. Discovery remains serial;
lowering and snapshots use the existing lowering mutex. No new concurrently
mutable registry is introduced. Published snapshots cannot accept new references.
Allocation failure behavior is unchanged; exhaustive new OOM qualification remains
open. Rejection never reparses source or switches to another execution path.

## Migration and acceptance

1. Retain the original/poisoned first-class callable baseline and exact executed
   binary. Keep forwarding, receiver, recursion, globals and phantom controls.
2. Replace AST-keyed reference/type publication and lookup with body/index APIs
   throughout collection, discovery, CFG production and placement snapshots.
3. Verify original and syntax-binding/type-poisoned execution returns42 in both
   Fast/Safe. Add indexed scope, range, duplicate, conflict and snapshot controls
   with a valid unmodified control preceding mutations.
4. Qualify existing source construction/placement invariants, product/database,
   generic/numeric/re-export/signature and applicable service source/program/AOT
   regressions on current producers. Retain unchanged portable consumer failures.

This is the use-site part of the shared body/reference contract. Complete body,
type/binder/declaration serialization and ordinary decoded-template admission
remain required. No blocker closure, final-condition closure or performance gain
is implied. No new Node comparison is authorized.
