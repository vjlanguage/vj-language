# VJ Execution Roadmap

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Updated:** 2026-09-03

**Purpose:** Register only plans that are unfinished, require evidence, or require decisions. Completed plans remain in their original files as historical evidence and are not re-expanded here.

## Current Conclusion

B00-B10 of the libhv to libuv migration are closed for macOS arm64 and Linux
arm64. Windows implementation and runtime acceptance are deferred. The network
migration no longer occupies the execution lane. First complete the Runtime
Superset B10 evidence-credit audit, then resume the earliest unfinished task,
P3-04. Existing out-of-order P3-05 changes must not count as progress.

## Mainline Tasks

There is one mainline: make VJ a real product with Node-class server
capabilities, tiered/JIT execution, fast startup, and a distributable runtime.

| Order | Task | Authority | Status | Exit |
|---|---|---|---|---|
| M0 | B10 evidence-credit audit | `evidence/vj-runtime-b10-evidence-credit-2026-09-03.md` | Complete | B07-B10 mapped as partial reusable input; no P5-P7 closure claimed |
| M1 | P3-04 effect system | `vj-runtime-node-competitive-batch-tasks-2026-08-26.md` | Complete | Pure/mutating/blocking/async/unsafe/resource metadata, diagnostics, JIT admission, and VM/native evidence are closed |
| M2 | P3-05/P3-06 runtime foundations | Same as above | Complete | Algebraic state, exhaustive matching, versioning, traits, static dispatch, plugin boundaries, and VM/native evidence |
| M3 | P4 JIT productization | Same as above and `vj-runtime-node-competitive-engine-matrix-2026-08-26.md` | P4-03 active: lower ordinary managed handlers into typed frame/value regions | Request/Response/JSON slot lowering, continuous optimized regions, explicit guards, and real VJBlog JSON/database evidence |
| M4 | P5 async and scaling | Same as above | Queued | Multi-worker VM/GC ownership, async resumption, streaming, and backpressure |
| M5 | P6 HTTP/Express product path | Same as above | Queued | Real VM/native paths for ordinary handlers, VJBlog, static APIs, and database APIs |
| M6 | P7 startup and release evidence | Same as above and `vj-release-distribution-architecture-plan-2026-07-18.md` | Queued | Startup image/snapshot, cold/warm startup, Node comparison, clean-machine, and formal packages |

Mainline acceptance always separates compiler/launcher startup, source-process
startup, prepared/native startup, and steady-state request execution. No single
microbenchmark can replace evidence from real `vj run`, VJBlog, and Express.

## Side-line Tasks

Side-line work may run in parallel, but it must not take the mainline owner or
declare mainline closure based on side-line evidence.

| Side line | Authority | Status | Handling |
|---|---|---|---|
| S1 Developer resource governance | `vj-dev-resource-governance-matrix.md`, `vj-dev-resource-batches-2026-09-01.md` | Batches 0/1/2 mostly complete; Batch 3 idle reclaim remains open; Batches 4/5 partially accepted | Maintenance/CI lane with confirmation gates; never auto-delete data volumes |
| S2 Release distribution | `vj-release-distribution-architecture-plan-2026-07-18.md` | Current macOS/Linux candidate mostly complete; formal macOS x86_64 evidence deferred | Add Intel evidence before expanding the formal four-target package |
| S3 Native Workflow residual | `vj-language-native-workflow-post-ga-residual-matrix-2026-08-16.md` | GA batches frozen; post-GA residuals remain open | Process only by residual owner; do not reopen WF-LANG-001 through WF-LANG-006 |
| S4 Grammar contract | `vj-language-grammar-contract-audit.md` | Independent authority queue | When grammar work is selected, take the earliest unchecked item in document order |
| S5 Self-hosting | `vj-language-self-hosting-plan-2026-08-14.md` | Proposed long-term plan | Keep C++20 as production owner; build reproducible bootstrap slices outside the current mainline |
| S6 C++ single-track cleanup | `cpp20-native-source-purge-matrix.md`, `cpp-single-track-removal-roadmap.md` | Ongoing governance | Process project code under `src/`; vendor/third_party remain exempt |

## Completed and Ignored

- libhv to libuv B00-B10: closed for the active macOS arm64/Linux arm64 scope.
- VJ Language Foundation LT-001 through LT-045, stdlib layer, and C-wave: complete; new language capabilities require a change proposal.
- Native Workflow WF-LANG-001 through WF-LANG-006: frozen/closed; only post-GA residuals remain relevant.
- Runtime P0 through P3-03: closed; do not re-split completed foundation contracts.
- Completed B00-B08 network, TLS, WebSocket, Express/VJBlog, soak, and comparison evidence: reusable input for M0; do not rerun.

## Plan Governance Rules

1. Plan status follows the authority document; supporting documents cannot override it.
2. Only one mainline task may be active at a time; current task M1 starts after the M0 mapping is recorded.
3. Completed items remain evidence only and do not become new backlog items.
4. Side-line work must be committed separately; out-of-order implementation cannot close the mainline.
5. Every closure requires owning-layer implementation, positive/negative tests, VM/native evidence, and documentation.
6. Unverified Windows, Linux x86_64 clean-machine, and formal-package scope must remain marked deferred/open; macOS arm64 evidence cannot substitute for it.

## Current Commit Boundary

Resource-governance code and scripts are committed separately from plan-state
synchronization and this roadmap. The dirty third-party submodule is excluded.
P3-04 is closed by commit `f9c404bcc` plus the aggregate evidence update in
the active Runtime authority. Any later effect-system change requires a
separate task, test, and commit.
