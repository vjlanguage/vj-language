# VJ Performance Regression — Observation vs Claim Wall

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-026.5`  
**Status:** Observations from product-lane perf gates are separated from
portability and hard-real-time claims. Completes `VJLANG-LT-026`.

## Purpose

A green `026.4` gate answers one question only:

> On a recorded host environment, do gateable warm wall times for the three
> product benches stay inside the `026.3` variation band relative to the
> checked-in `026.2` baseline?

It does **not** answer portability, hard-real-time, throughput marketing, or
release-readiness questions. Those remain owned elsewhere or explicitly refused.

## Allowed observations (may be stated when a gate is green)

| May say | Meaning |
|---|---|
| host-local regression check passed | Same `hostOs`/`hostArch`/`buildMode` as baseline |
| Gateable warm metrics inside band | `vm_run_real_s`, `native_run_real_s` under `026.3` |
| Cold/build recorded as observe | Not fail signals; may still be printed |
| Baseline seed from `022.5` | Historical host observation, not a product SLA |

## Forbidden claims (never implied by a green gate)

| Must not claim | Why |
|---|---|
| Portable / cross-host performance | Env mismatch demotes to `observe`; no multi-host matrix |
| Hard-real-time pause or frame bounds | `FOUNDATION-012`; GC default refuses hard-RT |
| QPS / FPS / throughput marketing | Excluded from `026.1` gate metrics |
| GC pause SLA from product benches | Use GC diagnostics / Stage Three acceptance, not 026 |
| Release candidate readiness | Owned by release / Stage gates, not this lane |
| Native always faster than VM | Numbers are host-local wall times only |

Cross-links that already refuse hard-RT / portability:

- `VJLANG-FOUNDATION-012` / `docs/plan/vj-language-gc-realtime-contract-2026-07-29.md`
- `022.1` `docs/plan/vj-language-product-perf-environment-2026-07-30.md`
- `022.5` `docs/plan/vj-language-product-perf-results-2026-07-30.md`
- `026.1`–`026.4` contracts each point claim separation here

## How to report results

Required template for docs, PRs, and CI summaries:

```text
Observation: product-lane warm wall-time gate (026.4) passed on
  hostOs=<…> hostArch=<…> buildMode=<…>
Non-claim: not a portability, hard-real-time, QPS/FPS, or release guarantee.
```

If env fields differ from the baseline seed, say `observe only` and do not
treat the run as a pass for marketing or cross-host comparison.

## Boundary vs Stage Three (`027`)

| Owner | Responsibility |
|---|---|
| `026.5` (this doc) | Claim wall for the perf **regression gate** surface |
| `027.3` | Broader GC-default and non-hard-real-time Stage Three acceptance |
| `027.1` | Aggregate performance and GC evidence review |

`026.5` does not replace `027.3`; it only fences what `026.4` may imply.

## Verification

```text
python3 scripts/checks/language/check_vj_perf_claim_wall_contract.py
python3 scripts/checks/language/check_vj_perf_regression_gate.py
```
