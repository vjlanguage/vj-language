# VJ Performance Regression — Stable Metrics and Measurement Commands

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-026.1`  
**Status:** Stable metric set and measurement commands for Stage Three
regression gates. Baseline storage format remains `026.2`. Variation policy
remains `026.3`. CI/local wiring remains `026.4`. Observation vs claim
separation remains `026.5`.

## Scope

Select **which metrics are stable enough to gate on** and **exact commands** to
collect them. Product baseline environments and inputs remain
`022.1` / `docs/plan/vj-language-product-perf-environment-2026-07-30.md`.
Host-local Stage Three numbers remain observations in `022.5` until `026.2`
stores versioned baselines.

Hard-real-time / portability refusal: `FOUNDATION-012`, `022.1` forbidden
claims, `026.5`. Gates never imply hard-real-time pause or frame bounds.

## Stable metric set (gateable)

| Metric ID | Unit | What it measures | Stability notes |
|---|---|---|---|
| `vm_run_real_s` | seconds (`real`) | Host wall time of `vj run <bench>` | Use **median of 3** warm-ish VM runs; module cache may be warm |
| `native_build_real_s` | seconds (`real`) | Host wall time of `vj build --emit exe` | One-shot per baseline refresh; noisy vs run |
| `native_run_real_s` | seconds (`real`) | Host wall time of linked exe | **Median of 3**; label cold first exec separately |
| `native_run_cold_real_s` | seconds (`real`) | First exe after link | Observation only; **not** a fail gate by default |

Rules:

1. Primary regression signal for product lanes is **`vm_run_real_s`** and
   **`native_run_real_s`** (warm medians).
2. `native_build_real_s` is recorded for trend, not a hard fail unless `026.3`
   explicitly enables it.
3. `native_run_cold_real_s` must never fail a gate by percentage alone
   (loader/startup dominated on debug hosts — see `022.5`).
4. Do **not** gate on GC pause microseconds, QPS, FPS, or allocation-rate
   marketing numbers from `std.gc` diagnostics.
5. Metrics without a matching `022.1` environment block are observations only.

## Product lanes (inputs)

| Lane | Benchmark path | Class |
|---|---|---|
| `server` | `benchmarks/product/serverRequestConnectionDbBench.vj` | Server |
| `game` | `benchmarks/product/gameFrameResourceStateBench.vj` | Game |
| `tool` | `benchmarks/product/toolScanParseParallelBench.vj` | Tool |

Minimum product fixtures from `022.1` remain available as smoke inputs; the
three `benchmarks/product/*` programs are the **regression measurement**
inputs.

## Measurement commands

Environment preamble (record before citing gate numbers):

```bash
uname -s; uname -m; uname -r
$VJ_ARTIFACT_ROOT/bin/vj --version
# plus cpuModel / buildMode / workdir / loadNote per 022.1
```

VM run (per lane, three iterations):

```bash
/usr/bin/time -p $VJ_ARTIFACT_ROOT/bin/vj run benchmarks/product/<laneBench>.vj
```

Native build + run (per lane):

```bash
tmpdir=$(mktemp -d)
/usr/bin/time -p $VJ_ARTIFACT_ROOT/bin/vj build benchmarks/product/<laneBench>.vj \
  --emit exe -o "$tmpdir/out"
/usr/bin/time -p "$tmpdir/out"   # iter1 = cold; repeat twice more for warm median
rm -rf "$tmpdir"
```

Extract `real` from `/usr/bin/time -p` stderr. Median of three for
`vm_run_real_s` and `native_run_real_s`.

## Explicit non-metrics for 026.1 gates (Forbidden as gate signals)

| Candidate | Why excluded from stable gates |
|---|---|
| GC `lastGcTimeUs` / pause histograms | Host-local; forbids hard-RT claims (`FOUNDATION-012`) |
| Instruction counts / cycles | Not portable across hosts |
| Express/router microbenchmarks | Outside Stage Three product-lane owner scope unless promoted |
| Single-iteration `real` | Too noisy; require median-of-3 |
| QPS / FPS marketing numbers | Product-lane wall time only for 026 gates |

## Boundary

| Owner | Responsibility |
|---|---|
| `022.1` | Environment + input contract |
| `022.5` | Host-local observation table + interim variation |
| `026.1` (this doc) | Stable metric IDs + commands |
| `026.2` | Baseline file format / storage |
| `026.3` | Acceptable variation / noise policy for gates |
| `026.4` | CI/local integration |
| `026.5` | Observation vs portability/hard-RT claim wall |

## Verification

`scripts/checks/language/check_vj_perf_regression_metrics_contract.py` verifies metric IDs,
lane paths, measurement commands, and forbidden-metric exclusions against
`022.1` / `022.5` and the three product benchmark files.
