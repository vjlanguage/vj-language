# Blank Identifier Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Selected and implemented for local variable declarations; assignment-left and parameter forms remain unimplemented
Scope: Static binding and execution of local declarations named `_`

## Evidence

The replacement checker loaded the actual VJBlog/Express source closure after
standard-library import spelling was normalized. Its first whole-graph check
reported 39 duplicate-local errors because existing VJ source uses repeated
`let _ = expression` declarations to discard results. This is a language
semantic mismatch, not a package or runtime failure.

## Decision

In a local variable declaration, `_` is a discard target, not a lexical name.
The declaration does not create a local binding and repeated discard
declarations do not conflict. An initializer is still fully type-checked and
evaluated once in source order, and its value is discarded. A typed declaration
without an initializer creates no runtime operation. A declaration without an
initializer or an inferable/declared type is rejected.

The name `_` cannot be read or captured because no binding exists. This
implementation does not yet define `_` as an assignment target, function
parameter, import binding, or `for-in` binding; those forms remain rejected
until their type and lowering rules are implemented.

## Design transfer

The Go specification defines `_` as a blank identifier: it can appear in a
declaration without introducing a binding, and it acts as a write-only discard
target. VJ adopts the no-binding rule for local declarations because the actual
application uses that form. Go's complete multi-value assignment and parameter
rules are not copied without corresponding VJ syntax and lowering support. See
the [Go specification on declarations and the blank identifier](https://go.dev/ref/spec#Declarations_and_scope)
and [blank identifiers](https://go.dev/ref/spec#Blank_identifier).

## Ownership and validation

- Name resolution skips declaration creation for a local `_` but visits its
  initializer normally.
- Body checking validates the initializer and does not allocate local type,
  mutability, or initialization facts for the discarded value.
- Typed HIR lowers an initialized discard to an expression statement, keeping
  side effects and evaluation order. An uninitialized typed discard lowers to
  an empty block.
- The product-pipeline regression test executes two assignments through
  repeated `let _` declarations and verifies both effects are retained.

This feature repairs a real static-check failure. It makes no startup,
throughput, latency, CPU, or memory claim.
