# Contextual array literals in null coalescing

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Confirmed root cause

The checker inferred `rows ?? []` operands independently. An unannotated fallback
literal retained an unknown element type even when the left side had a concrete
nullable nested array. IR conversion erased the literal element to Any, so the
complete application's createPage array construction was rejected.

The semantic owner now supplies the null-removed left array shape as the right
operand's expected type. Existing contextual literal checking validates every
nested element and records the exact inferred literal type. Dynamic Any left
operands remain dynamic. Nonliteral right operands keep their own inferred types;
no execution order or lazy evaluation rule changes. The runtime is not asked to
repair a missing static type.

## Qualification

The product/frontend build passes. The new frontend regression inspects complete
array-construction IR and requires the fallback's nested integer element type.
An unused function with a nested string fallback is rejected before execution.
Read-only review found no actionable semantic-change issue.

The application advances beyond createPage's erased array and stops in
loginConfigIsReady on unsupported comparison operands. An independent nullable
array execution case still fails on an untyped null argument pointer; nullable
array transport and execution are not qualified. Do not infer app readiness or
performance from semantic context coverage.

[Evidence](../plan/evidence/cpp-array-coalesce-context-2026-09-30.json).
All five complete-application performance results remain Unknown. No Rust/Cargo
code was modified or built.
