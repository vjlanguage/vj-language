# VJ-BOOT-029 — Deterministic bootstrap libraries

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference.

## Objective

Freeze libraries and algorithms whose version or implementation choices can
change bootstrap output.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 029.1 | inventory nondeterministic inputs | determinism inventory | all output-sensitive inputs listed |
| 029.2 | freeze map/sort/serialization rules | deterministic library contract | repeated output matches |
| 029.3 | freeze compression/hash/archive behavior | pinned implementation set | archive comparison passes |
| 029.4 | control generated-file and task ordering | canonical ordering rules | injected reorder fails |
| 029.5 | define reproducibility levels | R1/R2/R3 evidence contract | semantic, normalized, and byte-level claims are separated |
| 029.6 | add deterministic regression gate | focused gate | stage fixed point remains stable |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | bootstrap subset and stdlib contracts |
| E1 | pinned libraries, algorithms, and compatibility sources |
| E2 | randomized order and version-mismatch negatives |
| E3 | repeated stage builds produce equal normalized artifacts |
| E4 | stage3 and release archive gates consume the rules |
| E5 | algorithm-change policy and version bump recorded |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Deterministic | output-sensitive choices are controlled | `planned` |
| Versioned | algorithm/library changes are explicit | `planned` |
| Regression-safe | fixed-point gate catches drift | `planned` |
