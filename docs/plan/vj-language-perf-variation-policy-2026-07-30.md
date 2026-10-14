# VJ Performance Regression — Variation and Noisy-Measurement Policy

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-026.3`  
**Status:** Machine gate thresholds for comparing a candidate run to
`vj.perf.product.baseline.v1`. Metrics: `026.1`. Storage: `026.2`. CI wiring:
`026.4`. Claim wall: `026.5`.

## Scope

Define when a `(lane, metric)` comparison is `pass`, `fail`, or `observe`,
including startup noise floors and cold/warm rules. Promotes the interim
`022.5` host-local variation notes into the Stage Three gate policy without
adding hard-real-time or portability claims (`FOUNDATION-012`).

## Environment match (precondition)

Before applying numeric thresholds:

| Condition | Verdict for all gateable metrics |
|---|---|
| Candidate `hostOs` / `hostArch` / `buildMode` match baseline | Proceed to numeric rules |
| Any of those three mismatch | Entire comparison is **`observe`** (not fail) |
| Missing gateable metric or lane in candidate | Comparison **error** (treated as fail for gate scripts) |

## Gateable metrics

Only these metrics may produce `fail` under this policy:

- `vm_run_real_s`
- `native_run_real_s`

Always **`observe`** (never fail by threshold alone):

- `native_build_real_s`
- `native_run_cold_real_s`
- any other recorded metric

## Numeric rules (same host / buildMode)

Let `B` = baseline seconds, `C` = candidate seconds, both ≥ 0.

1. **Startup floor:** if `B ≤ 0.05` **or** `C ≤ 0.05`, relative percentage
   alone must not fail. Fail only if `C > B + 0.05` (absolute band).
2. **Warm band (default):** fail if and only if  
   `C > B + max(B * 1.0, 0.05)`  
   i.e. allow the larger of **+100% of baseline** or **+0.05s absolute**.
3. **Improvement:** `C ≤ B` is always `pass` for gateable metrics (when env
   matches).
4. **Cold native:** `native_run_cold_real_s` comparisons are always `observe`.
5. **Build time:** `native_build_real_s` is always `observe` under 026.3
   (may be promoted later by a new owner task).

Equivalent warm fail condition when both sides are above the floor:

```text
deltaAbs = C - B
deltaPct = (C - B) / B * 100   # if B > 0
fail if deltaAbs > max(B, 0.05)
```

When either side is ≤ 0.05s:

```text
fail if C > B + 0.05
```

## Noisy-measurement handling

| Noise source | Policy |
|---|---|
| Debug-build timer quantum / process startup | Covered by 0.05s floor |
| First native exec after link | Use cold metric; do not gate warm metric on it |
| Warm module cache vs cold VM | Prefer median-of-3; document cache state in `loadNote` |
| Host load / thermal | Record in `loadNote`; do not auto-widen bands |
| Cross-host compare | Env mismatch → `observe` only |

## Verdict summary

| Verdict | Meaning |
|---|---|
| `pass` | Env matches; gateable metric within warm/floor band (or improved) |
| `fail` | Env matches; gateable metric exceeds band |
| `observe` | Env mismatch, or non-gateable metric, or cold/build |

A product-lane gate run **passes** only when every gateable `(lane, metric)`
pair is `pass` and no comparison errors occurred.

## Forbidden

1. Failing a gate on GC pause, QPS, FPS, or cold-native percentage alone.
2. Applying Darwin debug baselines to Linux/release without env match.
3. Claiming hard-real-time or portable performance from these bands.

## Relationship to `022.5`

`022.5` remains the narrative observation table. `026.3` is the authoritative
numeric policy for JSON baseline comparisons. Numbers in the seed baseline
are still host-local seeds until `026.4` runs the compare in CI/local.

## Verification

`scripts/checks/language/check_vj_perf_variation_policy_contract.py` verifies this policy
text and executes the numeric verdict function on fixed synthetic cases
(floor, warm band, improve, observe-only metrics, env mismatch).
