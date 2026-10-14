# VJ Runtime `Result` ignored-value diagnostics contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the P3-01 ignored-result slice

## Policy

An expression statement whose checked type is the canonical applied
`Result<T, E>` is a compile-time error. A `Result` represents a success or a
caller-observed failure, so evaluating it and dropping the value silently is
not an accepted ownership boundary.

The diagnostic is emitted by the owning semantic type-checker path after the
expression has been checked. It is not a runtime warning, a linter-only rule,
or a native-only check. The diagnostic is:

```text
Result value must be handled or explicitly discarded with `let _ = ...`
```

The following forms consume the value and are valid:

- bind it to a named variable and use that value;
- bind it to `_` with `let _ = expression` when the caller intentionally
  discards the complete `Result` value;
- return it, match it, or pass it as an argument to another checked expression.

This slice identifies the canonical result by its applied `Result<T, E>` type
after type resolution. It does not affect ordinary enums, `Option<T>`, scalar
values, or dynamically typed `any` expressions whose concrete result type is
not known to the checker. No helper alias or compatibility wrapper is added.

## Evidence

Positive fixture:
`tests/misc/testStdResultIgnoredContract.vj` uses `let _ = produceResult()`
and runs successfully in the VM and native pipeline.

Negative fixture:
`tests/misc/testStdResultIgnoredInvalid.vj` evaluates `produceResult()` as a
bare expression statement and fails in semantic analysis with the exact
diagnostic above. The native pipeline checks the same failure before object
emission.

Observed on 2026-08-31:

- VM positive execution passed.
- VM negative compilation failed with the ignored-result diagnostic.
- Filtered native pipeline passed both rows (`2/2`).

This closes only the ignored-result diagnostic slice. Result boundary
migration and the aggregate P3-01 evidence gate remain open.
