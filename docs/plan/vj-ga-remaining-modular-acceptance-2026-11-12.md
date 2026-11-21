# Remaining VJ GA Follow-up Modules

<!-- GA-MODULE-CURRENT-SCORE:BEGIN -->
The [master GA module ledger](vj-ga-module-progress-2026-11-12.json) is the only overall scoring source. Its 341 unique atomic module IDs cover 44 VJBlog acceptance modules, 35 follow-up checkpoints, 25 release-gate modules, 223 P1/P2/P3 diagnostic, lifecycle, memory and performance-measurement modules, and 14 other independently scoped modules. The seven P1-P7 optimization contracts are status-only rollups outside the module denominator and do not add points. Every accepted atomic module adds exactly one cumulative point; later producer builds do not revoke prior scoped passes. Current module progress is **341/341 (100.00%)**, with 0 atomic modules open. Family counts are views of this shared score, not parallel scores.
<!-- GA-MODULE-CURRENT-SCORE:END -->

Accepted cumulative release gates apply to the producers and targets recorded in their evidence. The frozen release candidate has its own qualification inventory.

## Module isolation

- Define one scored module per independently executable contract. One module owns its mutable state, services, databases, logs, and receipt. A lane's API, migration, and worker commands stay together only when they intentionally share that module's database or lifecycle; separate runtimes and independent comparison or attribution checks receive separate module IDs.
- Run and retain evidence for one module at a time. The runner's repository-wide suite lock covers producer selection or rebuild and module execution across separate processes. Each module uses its catalogued evidence root for mutable state, services, databases, logs, and receipts. Immutable prerequisite receipts may be read; another module's mutable state may not be reused.
- Rerun an isolated service correctness module with `python3 scripts/checks/product/check_vj_service_correctness.py <binary> --evidence <module-root> --lanes <source|program|aot> --workloads <express|blog>`. The Blog workload keeps API, migration, and worker together because they intentionally share one module database; Express and each lane run in separate module roots.
- Run the blocked-write HTTP cancellation probe only as the independent `blog-cancellation` workload. It gets its own migration/API processes and fresh database per lane; ordinary Blog correctness and candidate-phase profiles do not include the cancellation probe.
- Keep correctness, cross-lane response equivalence, database-state equivalence, tier attribution, and phase timing as separate scored modules when the evidence evaluates them independently. A passing parent command cannot hide a failing module; fix the owning root cause and rerun only the affected isolated module.
- Candidate phase acquisition modules identify one lane and one workload. Blog API, migration, and worker remain together only because they share that Blog module's database; do not award one score point for an aggregate multi-lane profile.
- Bind every performance result to the exact producer, workload, target triple, OS/ABI, and configuration. Use native ARM64 for performance qualification. x86 results are correctness-only.
- Preserve failed acquisitions and their inputs. Do not rerun a completed module merely to refresh its point or overwrite its evidence.
- Keep the seven P1–P7 optimization contracts in the master ledger's status-only `rollups` catalog, outside the atomic module denominator. Their full acceptance boundaries determine goal closure but add no points; child modules do not automatically close a parent contract.

## Registry check

After accepting a module, update that module row with its evidence and accepted status, then run `make update-vj-ga-module-score`. It derives the family totals and overall percentage from module rows, so each newly accepted module adds exactly one point. `make check-vj-ga-module-score` verifies unique IDs, one-point weights, source-catalog coverage, checkpoint mappings, release-gate status, and isolation. A mismatch blocks the refresh; correct the module/evidence boundary before publishing the score.

## Open modules

<!-- GA-MODULE-OPEN:BEGIN -->
| Module | Family | Acceptance boundary |
|---|---|---|
<!-- GA-MODULE-OPEN:END -->
