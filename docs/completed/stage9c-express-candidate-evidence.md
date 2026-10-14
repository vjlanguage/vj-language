# Stage 9C Express Candidate Evidence Archive

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date**: 2026-06-28  
**Status**: Candidate archive for Stage 9C closure review  
**Scope**: Express release evidence for quick, long, stress, and performance validation

This document collects the current evidence bundle for the Stage 9C Express line so the release review has one stable place to inspect.

It is an archive of evidence, not a claim that every Stage 9C task is closed.

## Quick / Long / Stress Commands

The current named release-validation entrypoints are:

- `zig build test-w15-backend`
- `zig build test-w15-backend-long`
- `zig build test-w15-backend-stress`
- `zig build test-express-stress`

These are the release-facing batch commands used to separate quick, long-running, and stress validation.

## Express Candidate Release Checklist

Run this checklist before a Stage 9C Express candidate is reviewed or tagged:

1. Read the current Stage 9C source-of-truth docs:
   - `docs/stages/stage9c-express-execution-todo.md`
   - `docs/stages/stage9c-express-commercial-readiness.md`
   - `docs/stages/stage9-ga-launch-gate.md`
   - `docs/stages/stage9-product-release-todo.md`
2. Confirm the commercial boundary is still honest for the current candidate:
   - the first GA Express tier is explicit
   - Beta, experimental/perf-lab, and unsupported surfaces are still labeled correctly
   - the release notes do not claim broad Node Express parity
3. Run the release gates that matter for Express evidence:
   - `zig build test-w15-backend`
   - `zig build test-w15-backend-long`
   - `zig build test-w15-backend-stress`
   - `zig build test -Dasan=true -Dubsan=true`
   - `zig build -Doptimize=ReleaseFast`
4. Run the GA onboarding smoke checks:
   - `bash scripts/checks/product/express/check_express_ga_examples_compile.sh`
   - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTodoApiExample.vj`
5. Verify the candidate evidence bundle is up to date:
   - repeat-run coverage is recorded in `docs/stages/stage9c-express-execution-todo.md`
   - the archive set in this file matches the current release-validation commands
   - any RC/GA-facing performance decision in this candidate review cites `docs/project/RELEASE.md#stage-9-rcga-performance-regression-thresholds` plus the current snapshot in `docs/completed/stage9-benchmark-evidence.md`
   - any new candidate evidence is copied into the archive before review
6. Confirm the release identity is internally consistent:
   - version notes
   - tag name
   - changelog entry
   - artifact names
   - release notes

This checklist is the Express-specific candidate-release subset of the broader Stage 9A release gate.

The checklist is also available by name through:

- `make stage9-express-candidate-checklist`

## Repeat-Run Evidence

The Week 15 stress batch currently carries repeat-run coverage for the main Express surfaces that matter for commercial readiness:

- direct handler dispatch
- middleware and `next()` flow
- typed error pipeline and error escalation
- router and mounted-router flows
- request parsing and response lifecycle
- imported-module and nested-import regressions
- selected historical debug reproducers that still matter for release confidence

Representative repeat-run entries are tracked in:

- `docs/stages/stage9c-express-execution-todo.md`
- `scripts/loop/stage9-loop-state.md`

## Canonical Flow Summaries

The current repeat-run story for the canonical Express flows is:

| Canonical flow | Repeat-run summary |
| --- | --- |
| Direct handlers, middleware, and error pipeline | The supported request pipeline is represented by direct handler dispatch, middleware `next()` flow, and typed error escalation regressions, with the same surfaces recorded in the stress batch and the execution log. |
| Router, mounted-router, and response lifecycle | The routing tier is represented by router-heavy, mounted-router, request/response lifecycle, and small production-style app regressions, so the commercial support story is tied to real dispatch paths rather than helper-only proofs. |
| Imported-module and nested-import flows | The module/import story is represented by imported-symbol, transitive-import, and nested-router regressions, including the promoted historical debug reproducers that now participate in repeat-run evidence. |

The current archive set includes the stress-batch regressions already called out in the execution log, such as:

- `tests/express/testDirectHandlers.vj`
- `tests/express/testMiddleware.vj`
- `tests/express/testErrorMiddlewareFailureEscalation.vj`
- `tests/express/testRouterRouteBuilderContract.vj`
- `tests/express/testResponseLifecycle.vj`
- `tests/express/testTodoApiExample.vj`
- `tests/bugs/testAppCreateOnly.vj`
- `tests/module/workstream2/testModuleThreeHopImport.vj`

## Support Evidence Bundle

The first paid/supportable Express tier is backed by focused regressions on the exact surfaces we claim as GA:

- docs-backed onboarding: `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTodoApiExample.vj`
- access logging: `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAccessLogFormat.vj`
- handler diagnostics: `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testHandlerLookupContextContract.vj`
- route mismatch diagnostics: `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNegativePathHttpContract.vj`
- body-parser diagnostics: `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonBodyParserMiddleware.vj`
- body-parser diagnostics: `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testUrlencodedBodyParserMiddleware.vj`

## Performance Evidence Boundary

RC/GA-facing performance evidence for the current Stage 9 candidate must cite the canonical benchmark archive or one explicitly named benchmark-owner lane, not perf-lab manifests, loop notes, or ad-hoc local timing summaries.

This candidate archive does not restate the lane-local RC/GA threshold rules. Use `docs/project/RELEASE.md#stage-9-rcga-performance-regression-thresholds` as the single threshold owner and `docs/completed/stage9-benchmark-evidence.md` for the current blocking-versus-watchpoint snapshot.

This candidate archive also does not promote optimization wishlist/watchpoint lanes into release blockers. Use `docs/project/RELEASE.md#stage-9-performance-requirements-versus-optimization-wishlist` as the canonical blocker-versus-wishlist owner so only the named RC/GA-blocking workloads count as hard product-performance requirements on the current release line.

- Canonical archive: `docs/completed/stage9-benchmark-evidence.md`
- Canonical owner section: `docs/project/RELEASE.md#stage-9-benchmark-evidence-archive`
- Centralized threshold owner: `docs/project/RELEASE.md#stage-9-rcga-performance-regression-thresholds`
- Blocker-versus-wishlist owner: `docs/project/RELEASE.md#stage-9-performance-requirements-versus-optimization-wishlist`
- Internal-only Express/web claim boundary: `docs/project/RELEASE.md#public-express-web-and-perf-lab-performance-claims`

The current tracked Stage 9 benchmark evidence lanes are:

- `zig build bench-parser -- --generated -f json -o <local-comparison.json> --baseline benchmarks/benchmark_parser_cpp20.json`
- `zig build bench-runtime -- --throughput -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_cpp20.json`
- `zig build bench-runtime -- --startup -f json -o <local-comparison.json> --baseline benchmarks/benchmark_runtime_startup_cpp20.json`
- `zig build -Dmimalloc=true bench-memory -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_memory_cpp20.json`
- `zig build bench-express -- -f json -o <local-comparison.json> --baseline benchmarks/benchmark_express_cpp20.json`

Use the archive above for the current snapshot, baseline artifacts, and lane roles. Do not cite `scripts/benchmarks/express_perf.sh`, `benchmarks/express_performance_manifest.json`, `scripts/loop/stage9-loop-state.md`, PR comments, or local shell history as RC/GA-facing performance evidence in this candidate archive.

Treat `express/run_router_profile_matrix` and the other current watchpoint lanes as non-blocking optimization wishlist evidence in this candidate archive unless the canonical blocker-versus-wishlist owner and the centralized threshold owner promote them together in the same change.

Express/web performance remains internal-only at the RC/GA boundary unless a later release change explicitly promotes one exact owner lane with archived evidence. Until then, perf-lab router/profile tooling may still help maintainers, but it does not define candidate-facing performance proof.

## Archive Status

This bundle is the current candidate evidence archive for Stage 9C review.

It is intentionally narrower than the full product-release backlog and should be updated only when new release evidence materially changes the candidate set.
