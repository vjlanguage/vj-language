# Indexed expression lowering

## Boundary and root cause

The ordinary body package retains normalized expression IDs but the existing CFG
entry still requires AST provenance and checks pointer equality. A decoded body
has no such pointer. The selected migration makes a checked expression index the
execution identity; syntax pointers remain available only to the pre-existing
raw-expression diagnostic entry. It does not hydrate ASTs or add a decoder-only
lowerer. This belongs in compiler infrastructure and benefits backend packages
and agent-verifiable source-free execution.

LLVM separates IR values and instructions from source-level debugging identity
(https://llvm.org/docs/ProgrammersManual.html). VJ's retained checked expression
facts already contain topology, literals, conversion chains and diagnostics. Use
those facts directly rather than constructing another executable syntax owner.

## Invariants and migration

An expression use carries either a body-local expression index or a raw diagnostic
syntax reference. Indexed lookup validates bounds and resolves structure through
the body's expression-to-structure table. Operand and statement expression edges
retain indices. Source addresses are neither required nor dereferenced on that
path, including error reporting and cycle/depth rejection. Type, symbol and
callable identities retain their current owner contracts during this step.

The body and its existing type/instance generation outlive lowering. The use is a
borrowed value, owns no memory and is never a runtime or GC root. No scheduler,
concurrency, host capability, cancellation or shutdown contract changes. Existing
lowering transactions continue to serialize mutable type substitution. Missing,
cyclic or out-of-range facts reject; no source recovery or alternate tier runs.

First replace expression identity plumbing in the existing lowerer, then verify
lowering after all expression provenance pointers/maps are cleared. Pattern,
statement and declaration ownership and decoded instance admission remain open;
this step does not claim portable consumer success. Acceptance includes real
ordinary product/database regressions, explicit source-pointer retirement,
matching CFG behavior and unchanged representative service semantics. Renew
producer identities before carrying any earlier evidence forward. Expected
performance improvement remains unknown.
