# VJ Stage Three — Product Fixtures Under Measured Conditions

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-027.4`  
**Status:** Foundation server/game/tool product fixtures re-run with
host-local wall-time measurement under the `022.1` environment contract.
Claim walls remain `026.5` / `027.3`.

## Scope

1. Execute the three Stage Three–relevant product fixtures on VM and native.
2. Record `/usr/bin/time -p` wall times for VM run, native build, and native run.
3. Keep the existing correctness gate
   `scripts/checks/language/check_vj_product_fixtures_vm_native.sh`.
4. Refuse portability / hard-real-time / QPS interpretation of the numbers.

Does **not** replace product-lane bench baselines (`022`/`026`) or Stage Four
durable product fixtures (`028`+).

## Fixtures

| Lane | Path |
|---|---|
| server | `tests/misc/testServerProductFixture.vj` |
| game | `tests/misc/testGameProductFixture.vj` |
| tool | `tests/misc/testToolProductFixture.vj` |

## Environment fields (`022.1`)

Record at least: `dateUtc`, `hostOs`, `hostArch`, `buildMode`.

## Entry point

```text
./scripts/checks/stages/check_vj_stage_three_product_fixtures_measured.sh
```

## Reporting

```text
Observation: product fixtures measured under 027.4 on
  hostOs=<…> hostArch=<…> buildMode=<…>
Non-claim: not a portability, hard-real-time, QPS/FPS, or release guarantee.
```

## Forbidden

1. Treating measured fixture times as hard-real-time bounds (`027.3`).
2. Cross-host portability claims from a single host run (`026.5`).
3. Skipping the correctness VM/native gate.

## Host-local observation (development host)

| Field | Value |
|---|---|
| dateUtc | `2026-07-30T03:40:51Z` |
| hostOs | Darwin |
| hostArch | arm64 |
| buildMode | debug |

| Lane | vm_run_real_s | native_build_real_s | native_run_real_s |
|---|---:|---:|---:|
| server | 0.16 | 0.54 | 0.51 |
| game | 0.05 | 0.14 | 0.48 |
| tool | 0.06 | 0.13 | 0.49 |

Correctness: `check_vj_product_fixtures_vm_native.sh` passed after measurement.

```text
Observation: product fixtures measured under 027.4 on
  hostOs=Darwin hostArch=arm64 buildMode=debug
Non-claim: not a portability, hard-real-time, QPS/FPS, or release guarantee.
```

## Verification

```text
./scripts/checks/stages/check_vj_stage_three_product_fixtures_measured.sh
```
