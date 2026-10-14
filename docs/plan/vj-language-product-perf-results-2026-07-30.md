# VJ Product Performance Results and Allowed Variation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-022.5`  
**Status:** Host-local VM/native medians recorded for Stage Three product
benchmarks. Regression gates remain `VJLANG-LT-026`.

## Environment record

| Field | Value |
|---|---|
| `dateUtc` | 2026-07-30 |
| `hostOs` | Darwin |
| `hostArch` | arm64 |
| `hostKernel` | 25.5.0 |
| `cpuModel` | Apple M4 |
| `vjBinary` | `$VJ_ARTIFACT_ROOT/bin/vj` |
| `vjVersion` | vjlanguage v0.2.0-beta.3 |
| `buildMode` | debug (`zig build` default `zig-out`) |
| `workdir` | repository root |
| `loadNote` | development host; timings are observations only |
| `moduleCache` | VM runs used default module cache (warm) |

These numbers are **not** portability, QPS/FPS, hard-real-time, or release
performance claims (`022.1` forbidden claims).

## Inputs

| Class | Benchmark | Product fixture |
|---|---|---|
| Server | `benchmarks/product/serverRequestConnectionDbBench.vj` | `tests/misc/testServerProductFixture.vj` |
| Game | `benchmarks/product/gameFrameResourceStateBench.vj` | `tests/misc/testGameProductFixture.vj` |
| Tool | `benchmarks/product/toolScanParseParallelBench.vj` | `tests/misc/testToolProductFixture.vj` |

## Measurement

Commands follow `022.1`:

- VM: `/usr/bin/time -p $VJ_ARTIFACT_ROOT/bin/vj run <bench>`
- Native build: `/usr/bin/time -p $VJ_ARTIFACT_ROOT/bin/vj build <bench> --emit exe -o <temp>/out`
- Native run: `/usr/bin/time -p <temp>/out`

Three timed iterations per mode; table reports **median `real` seconds**.
Native build is recorded separately from native run. Native run iter1 after a
fresh link is treated as **cold process start**; iter2/iter3 are **warm**.

## Results (median `real`, seconds)

| Lane | VM run median | Native build (one-shot) | Native run median (3 iters) | Notes |
|---|---:|---:|---:|---|
| Server | 0.04 | 0.17 | 0.02 | VM iters 0.04/0.04/0.04; native run 0.47/0.02/0.02 |
| Game | 0.04 | 0.14 | 0.03 | VM iters 0.04/0.04/0.04; native run 0.46/0.03/0.02 |
| Tool | 0.04 | 0.15 | 0.03 | VM iters 0.04/0.04/0.04; native run 0.46/0.03/0.03 |

Cold first native exec (~0.46s) is process/loader startup noise on this host,
not product-lane work. Warm native medians exclude that effect via median of
three. Do not compare unlabeled cold native to warm VM.

## Allowed variation policy

Until `VJLANG-LT-026` defines machine regression thresholds, host-local
debug-build observations use this policy:

1. **Startup-dominated floor:** any `real` ≤ 0.05s is startup/timer noise;
   relative percentage deltas alone must not fail a product claim.
2. **Warm re-run band:** for warm iterations of the same binary/input/host/
   `buildMode`, allow the larger of **+100% of median** or **+0.05s absolute**.
3. **Cold vs warm:** first native exec after link may be many times slower;
   record it, but do not mix it into warm medians without a label.
4. **Cross-mode:** VM `vj run` vs native exe must stay separate columns.
5. **Cross-host / release:** different `hostOs`/`hostArch`/`buildMode` never
   inherit these numbers; require a new environment block.
6. **Forbidden:** QPS/FPS marketing, hard-real-time GC bounds, portability
   claims from this table alone.

## Verification

`scripts/checks/language/check_vj_product_perf_results_contract.py` verifies environment
fields, three-iteration median tables, cold/warm notes, and the variation
policy.
