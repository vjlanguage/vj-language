# Checked callable preparation before executable lowering

Status: implementation contract, 2026-10-18. Portable checked body/reference
encoding remains incomplete. Six checked generic consumers remain required
failures; this change alone cannot close that gate.

## Baseline and owner

The sealed checked-body-discovery-20261018T071038Z checkpoint verifies shared
immutable body discovery and delayed CFG lowering. CheckedSourceProgram still
reads named AST checked formals and async flags when preparing type roots and
lazy frame prefixes. Closure preparation reads inferred signatures, formal arrays
and global capture arrays from ASTLambdaExpr. Global lexical sharing repeats that
capture recovery, while non-global closures use sealed capture facts.

This is a second execution authority for the same callable contract. A decoded
body would need fake AST execution fields to enter the ordinary compiler. The
owning repair is to consume the same checked function entry and lambda structure
for preparation, lexical sharing and eventual lowering. Timing/memory effects are
unknown; no Node comparison or speedup is claimed from structural attribution.

## Design and invariants

Retain the exact sealed body and lambda structure index in each private closure
instance/descriptor. All closures, including initializer-owned closures, use the
same ordered formals/captures and checked signature. Global binding holes keep
their positions but do not become lexical shared slots. Concrete instance views
resolve generic types separately and never mutate a shared template body.

Named callable type-root discovery and lazy descriptors use the checked function
entry's formals and async flag. Its concrete signature must match formal count
before indexing parameter arrays. Closure signatures must be concrete functions
with exactly the sealed ordered formals. Preserve normal task result unwrapping,
value/local root tables, copied-value behavior and delayed executable lowering.

No additional eligibility cache, selector, evaluator, synthetic AST adapter or
runtime is introduced. This applies the explicit typed-local boundary described
in [Rust MIR](https://rustc-dev-guide.rust-lang.org/mir/index.html), using the
already implemented shared body. Reopening source fields or preparing a parallel
decoded frame contract would retain the wrong owner and is rejected.

## Lifetimes, concurrency, failure and migration

Closure descriptors retain an immutable shared body. Its checked type/binding
identities still retain the source generation as before; they are not portable
wire identities. Indexed structure references are validated before descriptor
publication. Construction remains private until the complete checked source
program publishes. Concurrent deferred jobs read the same retained body; existing
publication/cache locks and transaction failure semantics remain authoritative.

Missing body/index, wrong structure kind/identity, signature/formal mismatch,
invalid capture roots or slot overflow fail before execution. Failed preparation
publishes no partial descriptor. There is no source fallback. Complete new OOM
qualification remains open. No scheduler, ownership, GC/root, host-effect,
cancellation, shutdown or tier contract changes.

First reproduce syntax dependence after semantic checking but before source
program construction. Switch type-root discovery, lazy frame prefixes, global
capture sharing and deferred closure lowering to one retained checked record.
Retire the corresponding AST reads, keeping declaration pointers as provenance
only where they still identify the semantic generation.

## Acceptance and accounting

- Original and poisoned sync/async programs must execute42 in Fast/Safe. Poison
  named formal arrays/flags/body fields and closure signature/formal/capture/body
  fields before instance collection and frame preparation. Keep generic captures,
  expression/block closures, initializer closures and a captured-global hole.
- Clear semantic summary storage after collection and poison source locations;
  immutable discovery rescans and deferred execution must still pass.
- Preserve five malformed discovery controls, seven callable-entry controls and
  ten checked-call control types. Invalid metadata must reject before effects.
- Requalify guarded Fast/Safe product/database, ordinary generic roots,
  numeric/signature/re-export packages, bare async source/program/AOT and Fast
  representative service/cancellation/shutdown checks. Retain every failed attempt.
- Keep all six portable-template failures visible. Zero final-condition or major
  blocker-family closure is credited without the full original acceptance proof.

Placement: checked compiler core. Backend/automation benefit: one callable frame
contract can later be transported in packages. Agent benefit: one explicit
metadata owner and rejection boundary. Complexity: one shared body handle and
index per closure, offset by deleting duplicate AST capture/formal lookup paths.
Expected improvement, remaining effort and performance acceptance remain unknown.
