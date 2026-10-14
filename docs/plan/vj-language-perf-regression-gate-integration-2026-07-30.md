# VJ Performance Regression — CI/Local Gate Integration

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-026.4`  
**Status:** Local/CI entrypoint wired for product-lane perf regression contracts
and baseline self-compare. Claim wall is `026.5`.

## Scope

Integrate `026.1`–`026.3` and `026.5` into a single **local/CI command** that:

1. Runs the metric / storage / variation / claim-wall contract checkers.
2. Loads `benchmarks/product/perf_baseline_v1.json`.
3. Self-compares the baseline to itself (must be all `pass` on gateable metrics).
4. Optionally compares an external candidate JSON (`--candidate PATH`).

Does **not** re-measure live benches on every CI tick (measurement remains an
explicit operator refresh using `026.1` commands). A green exit is an observation
only; see `026.5`.

## Entry points

| Surface | Command |
|---|---|
| Direct | `python3 scripts/checks/language/check_vj_perf_regression_gate.py` |
| Makefile | `make check-vj-product-perf-gate` |
| Candidate compare | `python3 scripts/checks/language/check_vj_perf_regression_gate.py --candidate <file.json>` |

Exit codes:

| Code | Meaning |
|---|---|
| 0 | Contracts OK; no gateable `fail`; no comparison errors |
| 1 | Contract failure, parse error, missing lane/metric, or gateable `fail` |

`observe` rows print but do not fail the process.

## What CI/local runs today

Default gate (no `--candidate`):

1. `check_vj_perf_regression_metrics_contract.py`
2. `check_vj_perf_baseline_storage_contract.py`
3. `check_vj_perf_variation_policy_contract.py`
4. `check_vj_perf_claim_wall_contract.py` (`026.5`)
5. Baseline self-compare under `026.3` policy

Optional: pass a measured candidate JSON with the same schema as `026.2`.

## Refresh workflow (operators)

```bash
# Measure per 026.1, write candidate JSON matching vj.perf.product.baseline.v1
python3 scripts/checks/language/check_vj_perf_regression_gate.py --candidate /tmp/candidate.json
# On intentional baseline update, replace benchmarks/product/perf_baseline_v1.json
# and commit after review.
```

## Forbidden

1. Auto-rewriting the checked-in baseline from a failing candidate.
2. Treating live `/usr/bin/time` in this gate script as mandatory CI work.
3. Hard-real-time or portability claims from a green gate (`026.5`).

## Verification

```text
python3 scripts/checks/language/check_vj_perf_regression_gate.py
make check-vj-product-perf-gate
```
