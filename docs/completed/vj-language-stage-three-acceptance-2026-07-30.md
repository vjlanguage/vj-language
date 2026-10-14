# VJ Language Foundation Stage Three Acceptance

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Scope:** `VJLANG-LT-022` through `VJLANG-LT-027`  
**Acceptance owner:** VJ Language Foundation long-term task list  
**Owner task:** `VJLANG-LT-027.5`

## Result

Stage Three is accepted for GC observability, control-boundary documentation,
retention/ownership audits, and host-local product performance regression
gates.

Developers can measure runtime/GC behavior and apply documented control
profiles without VJ claiming unsupported hard-real-time or portable
performance guarantees.

## Evidence commands

The following commands passed on the current macOS ARM64 development host:

```text
python3 scripts/checks/stages/check_vj_stage_three_perf_gc_evidence.py --with-test-gc
python3 scripts/checks/language/check_vj_runtime_observability_reference_contract.py
python3 scripts/checks/language/check_vj_gc_default_non_hard_realtime_boundary_contract.py
./scripts/checks/stages/check_vj_stage_three_product_fixtures_measured.sh
make check-vj-product-perf-gate
```

Observed focused results:

- Stage Three perf/GC evidence: `23/23` checks passed (`zig build test-gc` 34/34);
- runtime observability reference published at
  [`docs/reference/vj-runtime-observability.md`](../reference/vj-runtime-observability.md)
  with `std.gc` linked from the language reference;
- GC-default (mark-sweep) and non-hard-real-time boundary stated in
  [`docs/plan/vj-language-gc-default-non-hard-realtime-boundary-2026-07-30.md`](../plan/vj-language-gc-default-non-hard-realtime-boundary-2026-07-30.md);
- product fixtures measured under `027.4` (Darwin/arm64/debug) with correctness
  VM/native gate green;
- product perf regression gate self-compare green under `026.3` / `026.5`.

## Public documentation

- Runtime observability:
  [`docs/reference/vj-runtime-observability.md`](../reference/vj-runtime-observability.md)
- Language reference Core Modules includes `std.gc`
- Perf claim wall: `docs/plan/vj-language-perf-claim-wall-2026-07-30.md`
- GC realtime refusal (baseline): `docs/plan/vj-language-gc-realtime-contract-2026-07-29.md`

## Explicit Non-claims

Stage Three acceptance does **not** assert:

- hard-real-time or soft-real-time GC pause bounds;
- cross-host portable performance;
- QPS/FPS marketing numbers;
- that unresolved ownership tasks `OWN-001`…`OWN-006` are fixed;
- Stage Four durable product validations (`028`+).

## Stage exit goal check

> Developers can measure and control runtime behavior without VJ claiming
> unsupported hard-real-time guarantees.

Satisfied with executable evidence for measurement (`023`/`026`/`027.1`/`027.4`),
control boundaries (`024`), claim walls (`026.5`/`027.3`), and a public
observability reference (`027.2`).
