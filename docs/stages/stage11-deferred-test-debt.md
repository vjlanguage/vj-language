# Stage 11 Deferred VJ Test Debt Buckets

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This file defines the explicit non-canonical VJ test buckets that remain outside
the maintained Stage 11 camelCase teaching surface.

These files still matter for correctness and regression protection.
They do not own normal VJ naming style.

The machine-readable source of truth is:

- `scripts/loop/stage11_deferred_vj_test_debt.txt`

The focused verifier for that manifest is:

- `python3 scripts/checks/stages/check_stage11_deferred_vj_test_debt.py`

## Buckets

### Historical Repros

This bucket contains older bug pins and narrow regression entrypoints whose job
is to keep a specific failure mode alive, not to model ideal product-facing VJ.

Current scope:

- `tests/bugs/*.vj`
- `tests/parser/vj/test_*.vj`
- `tests/variables/test_*.vj`
- `tests/module/importTest.vj`
- `tests/module/freshImportTest.vj`
- `tests/semantic/infiniteLoopTest.vj`

### Stress Fixtures

This bucket contains explicit high-volume or repeat-oriented execution lanes that
exist to pressure runtime/framework behavior rather than teach the default style
surface.

Current scope:

- `tests/express/testStress.vj`
- `tests/express/testNestedRouterStressLoop.vj`

### Synthetic Large Files

This bucket contains intentionally oversized or mechanically shaped files that
are useful for parser/runtime coverage but should not drive naming decisions for
normal VJ code.

Current scope:

- `tests/misc/testEdgeLargeFile.vj`

### Scratch / Temporary Files

This bucket contains ad hoc local probes that remain useful to keep visible but
must never be mistaken for canonical teaching surface.

Current scope:

- `tests/express/tmpcheck3.vj`
- `tests/tmpcheck3.vj`

## Rule

If a VJ test stays outside the canonical manifests because it is a historical
repro, stress fixture, synthetic outlier, or scratch probe, it must be named in
an explicit deferred bucket instead of being left implicit.
