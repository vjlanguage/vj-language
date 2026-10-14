# VJ Runtime `Option` / `Result` construction and matching contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-31
**Owner task:** `VJ-RUNTIME-SUPERSET-P3-01`
**Scope:** construction and pattern matching only

## Contract

Construction uses the canonical enum declarations in `std.result`. A
constructor's payload is checked against the concrete applied generic type
provided by its expected context or inferred from its arguments. A unit
variant has no payload; a tuple variant requires exactly its declared payload
count; and a one-payload tuple variant may use the direct single-pattern form.

Matching is checked against the subject's concrete applied enum type before
pattern bindings are used by the arm expression. A variant pattern must name a
variant of the subject enum. Literal payloads must be assignable to their
declared payload types, nested variant patterns are checked recursively, and
tuple payload patterns must preserve arity. Identifier and wildcard bindings
inherit the resolved payload type without introducing aliases or helper calls.

Invalid construction or matching is a semantic error and must not produce an
executable artifact. Valid construction and matching use the existing enum
discriminant and payload lowering in both VM and native execution.

This contract does not define propagation, serialization, FFI, async
continuations, ignored-result diagnostics, or boundary migration.
