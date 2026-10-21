# Blog Node database owner replacement

The ordinary Node Blog reference now uses one asynchronous database service for public reads, authentication, writes and transactions. The synchronous/worker environment selector and both worker implementation files have been removed. Duplicate public metadata/post-list implementations in the server were also removed; the shared public handler registration owns those routes. Express resolves from the application's pinned dependency graph.

## Verified movement

Evidence root: `docs/plan/evidence/blog-async-owner-20261019T064054Z`. The preimplementation boundaries and alternatives are in [the design](../design/vj-blog-async-database-owner-2026-10-19.md).

| Population | Current standalone Node result |
|---|---|
| Complete maintained Blog test population plus strict JSON tests | 68 passed, zero failed/skipped/canceled |
| Database owner controls | 14 passed, including actual native interruption, queue cancellation/limit, three storage profiles, stale/expired lease isolation, signed-64-bit extremes/blobs, rollback, partial startup cleanup and failed rollback retirement |
| Actual application lifecycle groups | Three passed: ordinary reads/auth/persisted mutation; HTTP disconnect after native SQL starts; SIGTERM after native SQL starts |
| Startup barrier shutdown | Passed after actual native initialization; every handle acknowledged close before process exit |
| Current VJ correctness continuity | All 29,158 pinned source identities and both qualified producer hashes unchanged |
| New VJ/Node comparisons or performance acquisitions | None |

The three application groups run the ordinary reference server. Native SQL traces precede reset/signal, and the native callback reports SQLITE_INTERRUPT. Subsequent requests succeed after client reset. Normal authentication creates a refresh-token row, and category creation/update is checked through an independent database connection. These checks are standalone diagnostics, not representative full-workload equivalence or performance evidence. The deliberately expensive diagnostic SQL view is installed only by the test fixture after real startup; production routes and SQL contain no test selector.

The initial sqlite3 6.0.1 dependency candidate failed signed-64-bit fidelity: a BigInt parameter became NULL and an INTEGER read rounded. That implementation and probe are retained. The final pinned dependency is @appthreat/sqlite3 9.1.0 with mixed integer reads, SQLite 3.53.4; actual source identity, native binaries and installed inputs are retained. The Node executable is v24.14.1 and its built-in SQLite version differs from the application's driver version. They are recorded separately.

Review found an expired rollback method that could target a reused writer and cancellation detachment before outstanding native work drained. Both were fixed and covered by native regression tests. Outstanding/concurrent transaction misuse poisons admission, interrupts native work, rolls back and retires handles at close. Failed BEGIN also enters rollback cleanup. The final scoped JavaScript review reports no remaining actionable findings.

The initial startup failed on a missing cmark-gfm native binding; its log is retained and the installed binding was rebuilt. Expected implementation/test-oracle failures are retained separately from the final accepted suite. Test-owned barriers and trace observers were corrected to retain event-loop liveness and recognize expanded SQL. No fallback runtime or benchmark-only production path was introduced.

## Acceptance boundary

The Node application's changed package identities make prior paired HTTP comparisons historical. The unchanged VJ correctness gate is authenticated here; it is not a new cross-runtime equivalence gate. Full Blog input/error/header behavior, files, auth edge cases, database effects, background publication, cancellation and shutdown must still be checked against VJ over a fixed complete workload. Remaining parser/middleware ordering differences have not been fixed by this database change. All six performance values and Node ratios remain unknown; zero additional final goal conditions are closed.

No VJ build, release, commit or push was performed in this acquisition. Installed dependencies are retained for ordinary application use. Temporary fixtures are removed by test finalizers; inputs, intermediate failures, review dispositions and accepted logs remain in the evidence directory.
