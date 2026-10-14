# VJ Runtime Closed-Enum Exhaustiveness Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This document records the closed-type exhaustive-handling slice of the second
`P3-05` checkbox in
`docs/plan/vj-runtime-node-competitive-batch-tasks-2026-08-26.md`.
It covers resolved finite enum subjects in `match` expressions. It does not
claim exhaustiveness for unresolved or open types, and it does not close
persisted-state version compatibility.

## Semantic contract

When the semantic analyzer resolves a match subject to a finite enum, every
declared variant must be covered by an irrefutable variant pattern or a
catch-all pattern. A literal or guarded payload pattern covers only the values
it can prove, so a remaining portion of that variant is a semantic error. The
diagnostic lists the missing qualified variant names, for example:

```text
Non-exhaustive match: missing arm(s) for: Phase::End
```

An unresolved subject remains on the existing conservative warning path; the
compiler does not invent a finite state set. This keeps the hard requirement
limited to closed types with an owning declaration and complete variant
metadata.

## Root-cause implementation

The existing enum coverage pass already computed missing variants, but emitted
them as warnings even after resolving a closed enum declaration. That owner
path now emits `SEMANTIC_SEVERITY_ERROR` for a known missing enum variant.
Unknown-type and generic fallback diagnostics remain warnings. No runtime
fallback, compatibility shim, or duplicate checker was added.

## Evidence

- `tests/misc/testMatchExhaustivenessContract.vj` passes complete direct and
  call-expression enum matches in VM and native lanes.
- `tests/misc/testMatchExhaustivenessIncompleteInvalid.vj` is rejected for its
  missing `Phase::End` arm in both VM and native compilation lanes by
  `scripts/checks/runtime/check_vj_match_exhaustiveness_vm_native.sh`.
- `tests/semantic/test_semantic_analyzer.cpp` verifies that a partial payload
  pattern is an error, while an irrefutable payload pattern plus every unit
  variant has no warning.
- `zig build test-semantic-analyzer` passed `44/44`; a fresh `zig build`
  completed successfully on the host target.

This closes only the closed-enum exhaustive-handling slice of P3-05. Open-type
fallback warnings, persisted state-variant compatibility, and the P3-05 parent
gate remain separate work.
