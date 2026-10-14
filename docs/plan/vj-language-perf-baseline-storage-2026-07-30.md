# VJ Performance Regression — Baseline Storage and Comparison Format

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-026.2`  
**Status:** Versioned JSON baseline format for Stage Three product-lane
regression. Metric IDs remain `026.1`. Variation thresholds remain `026.3`.
CI/local wiring remains `026.4`. Claim wall remains `026.5`.

## Scope

Define **where baselines live**, **JSON schema**, and **how a candidate run
compares** to a stored baseline. Does not set numeric fail bands (`026.3`) or
wire CI (`026.4`).

Authority for metric IDs and commands:
`docs/plan/vj-language-perf-regression-metrics-2026-07-30.md`.
Environment fields: `022.1`. Seed observations: `022.5`.

Hard-real-time refusal: `FOUNDATION-012`.

## Storage location

| Artifact | Path |
|---|---|
| Product-lane regression baseline | `benchmarks/product/perf_baseline_v1.json` |
| Schema id | `vj.perf.product.baseline.v1` |
| Human observations (non-gate) | `docs/plan/vj-language-product-perf-results-2026-07-30.md` |

Rules:

1. Gate comparisons read **only** the JSON baseline, not markdown tables.
2. Refreshing a baseline is an explicit owner action (commit the JSON); ad-hoc
   local numbers do not overwrite the checked-in file silently.
3. Lexer/`benchmarks/baseline.json` remains a separate microbench artifact and
   is **not** the Stage Three product-lane gate file.

## Schema (`vj.perf.product.baseline.v1`)

Top-level object:

| Field | Type | Required | Meaning |
|---|---|---|---|
| `schema` | string | yes | Exactly `vj.perf.product.baseline.v1` |
| `generatedUtc` | string | yes | ISO date or datetime of capture |
| `gitCommit` | string | no | Commit SHA when captured |
| `environment` | object | yes | Subset of `022.1` fields |
| `lanes` | array | yes | One entry per product lane |

`environment` required keys: `hostOs`, `hostArch`, `buildMode`, `vjVersion`.

Each `lanes[]` entry:

| Field | Type | Required | Meaning |
|---|---|---|---|
| `lane` | string | yes | `server` / `game` / `tool` |
| `benchmark` | string | yes | Repo-relative bench path |
| `metrics` | object | yes | Metric ID → number (seconds) |

`metrics` must include gateable keys from `026.1`:

- `vm_run_real_s` (median of 3)
- `native_run_real_s` (median of 3 warm-labeled)
- `native_build_real_s` (one-shot; recorded)
- `native_run_cold_real_s` (optional observation)

## Comparison format

A candidate run produces the **same schema** (or a strict subset with the same
`schema` and `lanes[].lane` set). Comparison is per `(lane, metric_id)`:

| Output field | Meaning |
|---|---|
| `lane` | Lane id |
| `metric` | Metric ID |
| `baseline` | Baseline seconds |
| `candidate` | Candidate seconds |
| `deltaAbs` | `candidate - baseline` |
| `deltaPct` | `(candidate - baseline) / baseline * 100` when baseline > 0 |
| `gateable` | true for `vm_run_real_s` / `native_run_real_s` only (until `026.3` expands) |
| `verdict` | `pass` / `fail` / `observe` — thresholds owned by `026.3` |

Rules:

1. Missing lane or missing gateable metric in the candidate is a comparison
   error (cannot pass).
2. Extra observation metrics are allowed; they do not fail by absence.
3. Candidate `environment.buildMode` / `hostOs` / `hostArch` must match the
   baseline for a **gate** comparison; mismatch forces `observe` only
   (`026.5` / `022.1`).
4. Do not compare markdown `022.5` tables to JSON mechanically in CI; refresh
   JSON from measured runs instead.

## Seed baseline

`benchmarks/product/perf_baseline_v1.json` is seeded from the host-local
`022.5` medians (debug Darwin arm64). Until `026.3`/`026.4` wire gates, the
file is storage format evidence only — not a green CI claim.

## Forbidden

1. Using lexer `benchmarks/baseline.json` as the product-lane gate.
2. Treating cold native as interchangeable with warm `native_run_real_s`.
3. Implying hard-real-time or cross-host portability from baseline equality.

## Verification

`scripts/checks/language/check_vj_perf_baseline_storage_contract.py` verifies this contract,
the seed JSON schema, lane paths, and metric keys against `026.1`.
