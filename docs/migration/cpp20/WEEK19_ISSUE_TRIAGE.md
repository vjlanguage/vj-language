# Week 19 — Issue Triage & Resolution

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> **Date**: 2026-06-17 (updated 2026-06-09)  
> **Status**: P1 complete; cross-module SIGSEGV root fix landed; P2 documented/deferred per v2.1 plan

## Executive summary

| Priority | Open at Day 91 | Resolved Day 92–95 + follow-up |
|----------|----------------|--------------------------------|
| **P0** | 0 | — |
| **P1** | 5 | **6/6** (incl. SIGSEGV root fix) |
| **P2** | 9 | **3 closed**, **6 deferred** (v2.1 / W20) |

📄 **Production distance assessment**: [docs/stages/stage7-production-readiness-assessment.md](../../stages/stage7-production-readiness-assessment.md)

---

## P1 — Resolved

| ID | Issue | Resolution |
|----|-------|------------|
| P1-1 | Stale cross-module struct docs | `CLAUDE.md` → Resolved Issues section |
| P1-2 | Express batch excluded | Re-enabled in `test_w15_backend_run_batch.c`; 9 tests fixed (builtin `assert` clash, Router API, `lambda_router`) |
| P1-3 | `bench-runtime` API drift | `benchmarks/runtime_bench.c` updated; `zig build bench-runtime` PASS |
| P1-4 | Stale `integration.c` | Arena lifetime fix; `tests/integration/README.md` |
| P1-5 | REPL C/C++ drift | `src/repl/README.md` dual-track note |
| P1-6 | Intermittent express SIGSEGV (cross-module) | **Root fix** — `ir_compile_module_support()` in `ir_builder.c` / `.cpp`; Phase 2b skip in `main.cpp`; module cache in `module.c`. 500/500 `testCrossModuleFix.vj`; `test-w15-backend` 64/64. Assessment: `docs/stages/stage7-production-readiness-assessment.md` |

### Express test fixes

- Renamed local `assert` → `test_assert` (conflicts with builtin `assert`)
- `testRouter.vj` / `testIntegration.vj` → `router_get_data()` JSON API
- `test_fn_*` / `testSimple_lambda.vj` → `express/lambda_router` (removed references to non-existent `fn_router`)

### Batch runner

- Retry (3×) for intermittent subprocess crashes under rapid `vj run` — **harness mitigation**; target removal after flake rate ≈ 0
- `*_profile.vj` excluded from 8s batch (long-running benchmarks; e.g. `testRouter_profile.vj` ~42s)

---

## Production readiness (2026-06-09)

Stage 7 component checklists are largely complete; **product-grade release is not**. Summary:

| Dimension | ~Completion |
|-----------|-------------|
| Compiler breadth | 75% |
| Runtime / module correctness | 50% |
| Production stability | 40% |
| Stdlib & real apps | 35% |
| Ecosystem & release ops | 25% |

Full analysis: [stage7-production-readiness-assessment.md](../../stages/stage7-production-readiness-assessment.md)

---

## P2 — Status

| ID | Item | Status |
|----|------|--------|
| P2-1 | C++ class refactors (TestRunner, DebugServer, REPL, …) | **Deferred v2.1** |
| P2-2 | Namespace rename (`TypeView` → `vj::semantic`) | **Deferred** — incremental |
| P2-3 | ~145 legacy doc broken links | **Deferred** — migration scope PASS; widen incrementally |
| P2-4 | ~70 clang-tidy Malloc warnings | **Accepted** — excluded from HIGH gate |
| P2-5/P2-6 | Dual-track C/C++ docs | **Done** — `build-system-guide.md` |
| P2-7 | Vendor TODOs | Out of scope |
| P2-8 | Project `src/` TODO markers | **0** (unchanged) |
| P2-9 | ASAN/UBSAN full pass | **W20 Day 97** |

---

## Verification (Day 95 + 2026-06-09)

```bash
zig build test                    # PASS
zig build bench-runtime           # PASS
make check-links --scope migration  # PASS
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/test_*.vj  # 29/29 PASS (individual)
zig build test-w15-backend        # 64/64 (profile tests excluded)
# Stress: testCrossModuleFix.vj × 500 — 0 failures (2026-06-09)
```
