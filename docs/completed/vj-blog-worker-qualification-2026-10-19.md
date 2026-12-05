# Blog worker ownership qualification

The ordinary VJ worker now checks migrated schema readiness instead of invoking bootstrap. It runs against a migrated production database without administrator provisioning credentials. Migration still owns DDL, seed rows and migration metadata. No compiler, runtime, scheduler, tier selector or host build changed.

The Node reference now has an ordinary asynchronous publication executable and service. Each iteration uses the existing API database owner, awaits the same atomic UPDATE and acknowledged close, emits its result, then waits. Its default root maps to the repository's vjblog directory. Explicit roots are covered by actual process tests.

| Fixed population | Result | Limit |
|---|---|---|
| Fast/Safe service source/program/AOT | 480 validated responses | VJ-only regression |
| Worker, two configurations by three lanes | Six positive/cancellation/diagnostic populations pass | Failure exit contract remains open |
| Production without administrator configuration | Six one-shot runs; schema and seed rows unchanged | Readiness checks five table names, not full columns/versions |
| Due publication and future retention | Six loops validate output and full logical database effects | Fixed closed seed includes a distinct future row |
| Active native publication cancellation | Six interrupted UPDATEs preserve full schema/rows and release locks | Isolated pending writer lease witnessed after readiness |
| Missing schema | Six diagnostics; no created tables | All six VJ processes exit zero despite main returning one |
| Standalone Node suite | 79/79 pass, including ten worker controls | No Node comparison or performance acquisition |

Node controls observe native trace start, SQLITE_INTERRUPT acknowledgement, rollback and acknowledged close. They also cover sleep cancellation, filtering, idempotence/reconnect and close-error propagation. The VJ checker observes three consecutive SQLITE_BUSY writer probes after the post-readiness loop announcement in an isolated database with exactly one writer. A slow trigger keeps publication pending until SIGTERM. Full logical state remains unchanged and an independent exclusive transaction succeeds after shutdown. Probes persist incrementally, including failure paths.

The authenticated parent source inventory has 29,158 entries; its only changed bound source is vjblog/worker.vj. All 54 parent installed inputs retain their identities. The final worker checker additionally binds the application/package closure, installed prefix, checker/helper, Python executable, transformed closed seed and generated programs, and regenerates that closure at completion. Unchanged compiler/package/runtime results are inherited through this proof; they were not rerun or counted as newly executed jobs.

The retained baseline rejects a migrated production database without provisioning credentials. Preliminary checker revisions remain as historical evidence; only qualified-fast-worker-ownership and qualified-safe-worker-ownership are the final worker populations. Seed provenance records its deterministic far-future date transformation.

The CLI currently tests retained product-result presence without consuming its integer value. Therefore the worker's missing-schema branch returns one but exits zero. Node's missing-schema process exits one. A language/CLI entry-result decision, caller/fixture compatibility audit, owning implementation and affected requalification are required. Do not hide this discrepancy in Node or equate shell zero with worker success.

The full replacement prerequisite remains false. No new paired Node acquisition was performed. Previous 250 bounded HTTP/Blog pairs remain historical for their original inputs after the application identity changed. All six performance values and ratios remain unknown; no final goal condition closed.

See [design](../design/vj-blog-publish-worker-owner-2026-10-19.md), [verification](../plan/evidence/publish-worker-20261019T071047Z/verification.json) (unavailable) and [seal](../plan/evidence/publish-worker-20261019T071047Z/seal.json) (unavailable).
