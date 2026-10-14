# VJ Product Performance Reproducible Environments and Inputs

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-022.1`  
**Status:** Contract defined for Stage Three performance baselines. Server,
game, and tool benchmark suites remain `VJLANG-LT-022.2`–`022.4`. Result
recording and variation policy remain `022.5`. Regression gates remain
`VJLANG-LT-026`.

## Scope

Lock how Stage Three product performance baselines are measured: which host
metadata to record, which inputs are canonical, which commands are
reproducible, and which claims are forbidden. This task does **not** add
benchmarks or claim portability/hard-real-time guarantees.

## Reproducible environment record

Every baseline run must record these fields before citing numbers:

| Field | Required value source |
|---|---|
| `dateUtc` | UTC date of the run |
| `hostOs` | `uname -s` (e.g. Darwin, Linux) |
| `hostArch` | `uname -m` |
| `hostKernel` | `uname -r` |
| `cpuModel` | Host CPU brand string when available |
| `vjBinary` | Path to measured `$VJ_ARTIFACT_ROOT/bin/vj` |
| `vjVersion` | `vj --version` first line |
| `buildMode` | `debug` / `release` / `release-safe` as built |
| `workdir` | Absolute repository root used for relative fixture paths |
| `loadNote` | Brief note if host was busy / thermal / battery |

Optional but recommended: git commit SHA, `sysctl`/`nproc` core count, RAM size.

Rules:

1. Numbers without this environment block are **observations only**, not
   baselines for `022.5` / `026`.
2. Cross-host comparison requires matching `buildMode` and the same input set;
   mismatched hosts never justify a portability claim.
3. GC remains default; hard-real-time pause bounds are never implied
   (`FOUNDATION-012` / Stage Three exit goal).

## Canonical input set (Stage Three product baselines)

| Product class | Canonical input | Path | Notes |
|---|---|---|---|
| Server | Server product fixture | `tests/misc/testServerProductFixture.vj` | DB + task admission shape |
| Game | Game product fixture | `tests/misc/testGameProductFixture.vj` | Frame/resource/task shape |
| Tool | Tool product fixture | `tests/misc/testToolProductFixture.vj` | Parallel scan/fail shape |
| Shared Stage Two users | Gap-fill users | `tests/misc/testStageTwoPromotedCapabilityUsers.vj` | Process/socket/db/time slice |

Later owners (`022.2`–`022.4`) may add dedicated benchmark programs under
`benchmarks/` but must keep these fixtures as the minimum reproducible product
input set unless a replacement owner updates this contract.

Inputs must be:

1. Checked into the repository (no network download for the measured path).
2. Deterministic given the same binary and host (no wall-clock sleeps that
   dominate the measured interval unless the benchmark is explicitly a wait
   benchmark).
3. Runnable on both VM (`vj run`) and native (`vj build --emit exe` then exec).

## Measurement commands

Primary wall-clock command (host-local, same as `009.5` precedent):

```bash
/usr/bin/time -p $VJ_ARTIFACT_ROOT/bin/vj run <fixture>
```

Native path:

```bash
/usr/bin/time -p $VJ_ARTIFACT_ROOT/bin/vj build <fixture> --emit exe -o <temp>/out
/usr/bin/time -p <temp>/out
```

Rules:

1. Prefer `/usr/bin/time -p` for portable `real`/`user`/`sys` lines.
2. Separate **compile/build** time from **run** time; never sum them into one
   unlabeled number.
3. Cold vs warm: record whether the run used VJ module cache (default) or
   `--no-cache`. Baseline rows must state which.
4. Minimum of **three** timed iterations per mode for `022.5` result tables;
   report median `real` unless a later gate defines otherwise.
5. Do not use interactive profilers as the only baseline evidence; they may
   supplement (`vj profile`) but are not a substitute for timed runs.

## Forbidden claims

1. Portability of timings across OS/arch without matched environment records.
2. Throughput/QPS/FPS product marketing numbers from these fixture timings alone.
3. Hard-real-time or bounded GC pause guarantees.
4. Treating debug-build timings as release performance evidence.
5. Comparing VM `vj run` times to native exe times without labeling both.

## Relationship to adjacent owners

- Host-local product fixture timings precedent: `VJLANG-LT-009.5`
- Server/game/tool benchmark suites: `VJLANG-LT-022.2`–`022.4`
- Variation recording: `VJLANG-LT-022.5`
- Regression gates: `VJLANG-LT-026`
- GC/non-hard-real-time boundary: `VJLANG-FOUNDATION-012`

## Verification

`scripts/checks/language/check_vj_product_perf_environment_contract.py` verifies the
environment fields, canonical inputs, measurement commands, and forbidden
claims.
