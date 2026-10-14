# VJ Language Grammar Gap Closure Buckets

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This document freezes the remaining grammar-gap closure scope into a finite,
quantified checklist so repeated goal-mode execution cannot expand itself by
discovering new parent tasks.

This file is a planning and execution-control document for:

- `VJLANG-GAP-033`
- `VJLANG-GAP-034`

It does not override the status authority of
`docs/plan/vj-language-grammar-contract-audit.md`. The authoritative audit
remains the only task-status source for `VJLANG-GRAMMAR-*` and GAP completion.

## Operating rules

Every repeated grammar-gap execution turn must follow these rules:

1. Read the authoritative audit first.
2. Read this frozen bucket checklist before selecting work.
3. Select work only from the buckets and subtasks defined here.
4. Do not introduce a new parent scope under `VJLANG-GAP-033` or
   `VJLANG-GAP-034`.
5. Do not expand the queue through same-shape `N+1` variants.
6. Any newly discovered issue must be mapped into an existing bucket or marked
   as deferred outside the current grammar-closure wave.
7. Each turn may complete at most one smallest remaining subtask.
8. Each turn must update the quantitative counts for the touched bucket.

## Status model

Each bucket and subtask must use these fields:

- `plannedSubtasks`
- `completedSubtasks`
- `remainingSubtasks`
- `completionPercent`
- `status`: `not-started | in-progress | blocked | complete`
- `evidence`: authoritative audit lines, verification commands, or fixture ids
- `nextTask`: exactly one next allowed subtask when the bucket is not complete

Use this formula:

- `remainingSubtasks = plannedSubtasks - completedSubtasks`
- `completionPercent = completedSubtasks / plannedSubtasks * 100`

## Frozen bucket inventory

> Historical planning note: this inventory is a taxonomy, not task-status
> authority. The authoritative Batch 1012 reconciliation in
> `vj-language-grammar-contract-audit.md` closes the frozen wave at
> `GAP-033` 52/52 and `GAP-034` 46/46. The detailed scopes below remain useful
> evidence labels, but must not be read as pending work.

## Current Frozen-Wave Status (2026-07-20)

The frozen closure wave is complete:

```text
GAP-033: 52 planned / 52 complete / 0 remaining / 100%
GAP-034: 46 planned / 46 complete / 0 remaining / 100%
Overall: 98 planned / 98 complete / 0 remaining / 100%
```

There is no next task in this frozen checklist. Wider ownership, escape,
lifecycle, and generated-boundary work mentioned in historical evidence is not
silently marked complete; it must receive a new finite owner-authoritative
scope before execution. Release RLS-001 remains the current project priority.

## `VJLANG-GAP-033`

Goal: close the remaining composed generic/union/nullable/`any` execution,
ownership, and ABI boundaries without expanding the parent scope.

### GAP-033-01 Composed literals

- `plannedSubtasks`: 4
- `completedSubtasks`: 4
- `remainingSubtasks`: 0
- `completionPercent`: 100
- `status`: complete
- `evidence`: `VJLANG-GAP-033-01.01` through `.03` in the authoritative audit;
  VM and `vjc --check` positive/negative fixtures plus `zig build test-native-pipeline`
  (266 tests) passed on 2026-07-20. `.03` also restores `[T] | U` parsing in
  both RD and LL(*) paths.
- `nextTask`: none; the frozen closure wave is complete in the authoritative
  Batch 1012 reconciliation.
- Scope:
  - composed scalar literals
  - composed object literals
  - composed array literals
  - literal diagnostics preserving original composed source type

### GAP-033-02 Composed collections

- `plannedSubtasks`: 6
- Scope:
  - nested collection composition
  - nullable collection elements
  - union arrays
  - collection/object mixed composition
  - collection values containing callable values
  - collection behavior across VM/native paths

### GAP-033-03 Module-boundary inference and substitution

- `plannedSubtasks`: 6
- Scope:
  - imported generic owner substitution
  - cross-module generic inference
  - substitution through exported aliases/types
  - imported generic operators
  - imported callable type transport
  - module-boundary diagnostics preserving original source type

### GAP-033-04 Empty literal contextual typing

- `plannedSubtasks`: 4
- Scope:
  - empty array contextual typing
  - empty object contextual typing
  - nullable empty literal typing
  - guarantee that no empty literal silently degrades to `any`

### GAP-033-05 Overload lookup and narrowing after substitution

- `plannedSubtasks`: 6
- Scope:
  - overload lookup after generic substitution
  - match narrowing under composed types
  - path/member narrowing under composed types
  - module-boundary narrowing
  - nullable/union narrowing parity
  - diagnostics for failed narrowing/dispatch

### GAP-033-06 Boxing, equality, and serialization

- `plannedSubtasks`: 6
- Scope:
  - boxing for composed values
  - equality for composed values
  - serialization/stringify for composed values
  - `any` round-trip preservation
  - representation stability across backends
  - diagnostics preserving original composed source type

### GAP-033-07 VM/native ABI transport

- `plannedSubtasks`: 8
- Scope:
  - argument transport
  - return transport
  - module-boundary transport
  - callable parameter transport
  - callable return transport
  - imported operator/call transport
  - no silent representation drift across VM/native
  - explicit-conversion-only representation changes

### GAP-033-08 Aggregate escape, lifecycle, and ownership

- `plannedSubtasks`: 12
- Scope:
  - closure-containing object/aggregate values
  - aggregate escape across calls/modules
  - aggregate cleanup/final reclamation
  - non-async aggregate lifecycle boundaries
  - VM root ownership boundaries
  - native root ownership boundaries
  - returned-root transfer boundaries
  - reset/cleanup/release boundaries
  - interface-wrapper aggregate ownership
  - closure cell/environment aggregate ownership
  - global/frame/iterator aggregate ownership
  - final distinct non-async aggregate lifecycle ownership boundaries still open

### `VJLANG-GAP-033` total

- `plannedSubtasks`: 52

## `VJLANG-GAP-034`

Goal: convert remaining syntax-promise negatives and ambiguity coverage into a
finite corpus with parser parity and downstream verification.

### GAP-034-01 Missing delimiters and operands

- `plannedSubtasks`: 8
- Scope:
  - missing closing delimiters
  - missing separators
  - missing operands
  - malformed grouped expressions/types/patterns

### GAP-034-02 Ambiguous braces, angles, and arrows

- `plannedSubtasks`: 6
- Scope:
  - brace ambiguity
  - angle-bracket ambiguity
  - arrow ambiguity
  - parser rejection instead of silent reinterpretation

### GAP-034-03 Newline and ASI boundaries

- `plannedSubtasks`: 8
- Scope:
  - `return`
  - `throw`
  - multiline calls
  - member continuation
  - index continuation
  - `else`
  - `catch`
  - `finally`

### GAP-034-04 Reserved keywords

- `plannedSubtasks`: 5
- Scope:
  - reserved-word rejection
  - reserved-word contextual use
  - future-reserved identifiers
  - keyword misuse diagnostics

### GAP-034-05 Invalid modifier and import combinations

- `plannedSubtasks`: 7
- Scope:
  - invalid modifier order
  - invalid declaration modifier combinations
  - invalid import combinations
  - invalid alias/default/named import combinations
  - malformed module path/import shape cases

### GAP-034-06 Malformed literals

- `plannedSubtasks`: 8
- Scope:
  - malformed numeric literals
  - malformed string literals
  - malformed char literals
  - malformed escapes
  - malformed separators
  - malformed exponent forms
  - malformed interpolation forms

### GAP-034-07 Unsupported but tokenized operators

- `plannedSubtasks`: 4
- Scope:
  - tokenized but unsupported operators
  - stable rejection
  - no silent reinterpretation
  - diagnostic/span/recovery verification

### `VJLANG-GAP-034` total

- `plannedSubtasks`: 46

## Combined closure total

- `plannedSubtasks`: 98
- `rule`: this number is the frozen planning baseline for the current grammar
  closure wave
- `rule`: future discoveries may reduce completed confidence, but may not add a
  new parent bucket

## Completion rules

A bucket is complete only when all of its planned subtasks are complete and the
evidence is recorded in the authoritative audit.

`VJLANG-GAP-033` is complete only when:

1. all 52 planned subtasks are complete
2. no composed type silently degrades to `any`
3. no backend changes runtime representation without an explicit conversion
4. diagnostics preserve the original composed source type

`VJLANG-GAP-034` is complete only when:

1. all 46 planned subtasks are complete
2. every active production has at least one positive, one malformed, and one
   composition case
3. RD and LL(*) agree on acceptance, normalized AST for positives, diagnostic
   category, primary source span, and recovery progress for negatives
4. accepted boundary cases also pass the required downstream verification path

## Required turn report format

Every repeated goal-mode turn must emit a compact quantitative report in this
shape:

```text
Grammar gap closure status

GAP-033: 52 planned / 52 complete / 0 remaining / 100%
GAP-034: 46 planned / 46 complete / 0 remaining / 100%
Overall: 98 planned / 98 complete / 0 remaining / 100%

Bucket touched: none; frozen wave closed
Completed this turn: none
Evidence: authoritative audit R001..R004 and Batch 1012 reconciliation
Next allowed task: none; re-scope any wider follow-up before execution
```

If a bucket is partially complete, report:

- completed subtasks
- remaining subtasks
- exact next allowed subtask

Do not report free-form “continue Batch N” status without bucket counts.

## Goal prompt template

Use this prompt shape for repeated execution:

```text
Work only against the frozen GAP-033 / GAP-034 closure buckets in
docs/plan/vj-language-grammar-gap-closure-buckets.md.

For every turn:
1. Read docs/plan/vj-language-grammar-contract-audit.md first.
2. Read docs/plan/vj-language-grammar-gap-closure-buckets.md.
3. Determine which frozen bucket subtasks are already complete from explicit
   evidence only.
4. Report quantitative totals for GAP-033, GAP-034, and overall:
   - planned
   - completed
   - remaining
   - percent complete
5. Select only the earliest allowed remaining subtask from the frozen list.
6. Do not create a new parent scope.
7. Do not expand by same-shape N+1 variants.
8. Any newly discovered issue must be mapped into an existing bucket or marked
   deferred outside this grammar-closure wave.
9. Complete at most one smallest subtask this turn.
10. At the end, update the counts and identify exactly one next allowed task.
```

## Initial execution note

The first turn after adopting this document should be a reconciliation turn:

1. map existing authoritative audit evidence into these frozen buckets
2. estimate completed vs remaining counts per bucket
3. identify uncertain mappings explicitly
4. select one next allowed subtask only after the counts are reconciled

That first reconciliation turn is required so later turns can report measured
progress instead of discovery-driven progress.
