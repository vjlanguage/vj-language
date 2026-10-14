# VJ Runtime `Option` / `Result` propagation contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-31
**Owner task:** `VJ-RUNTIME-SUPERSET-P3-01`
**Scope:** explicit propagation through typed match expressions

## Contract

Propagation in this slice is explicit: a function may inspect a concrete
`Option` or `Result` with `match` and return the corresponding variant from
each arm. The enclosing expected return type flows into every expression arm,
so generic parameters that are absent from one constructor's payload remain
fixed by the declared return type rather than becoming an unconstrained bare
generic enum.

Each arm is still checked independently. A success payload must match `T`, an
error payload must match `E`, and a nested match must preserve the same applied
type at its own return boundary. Invalid propagation is a semantic error and
must not produce an executable artifact.

This slice does not introduce a `?` operator or hidden early-return helper.
Propagation remains ordinary VJ control flow and enum construction. Async
continuation propagation, serialization, FFI, ignored-result diagnostics, and
boundary migration remain outside this contract.
