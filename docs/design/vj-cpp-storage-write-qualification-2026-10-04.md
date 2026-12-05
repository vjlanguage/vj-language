# Five-Policy Persisted Write Qualification

## Result and evidence boundary

All five retained ReleaseFast C++ strategies pass ordinary source application
write qualification against Node worker1 under both rollback + FULL and WAL + FULL.
Six component tests, 800 validated PATCH responses and twenty normal process exits
are retained. Each process performs real authentication and two qualified warmup
updates before forty timed updates. This diagnostic stage admits no performance
score and does not resolve the historical trace write-p95 outlier.

The normal benchmark now records each client's expected final row and the exact
rows observed before shutdown and after application owners close. It uses the
same existing read-only queries at the same measurement boundaries. Both runtimes
produce version 20 for each of the two clients, including trimmed names, explicit
slugs, newlines, quotes, backslashes and UTF-8 description data. Independent
post-exit reopening verifies those rows and SQLite integrity for every cohort.

## Qualification and replay

The original acquisition driver retains source, product, Node/comparator and
Rust/Cargo identities, owns descendant cleanup, and independently checks actual
internal-APFS database paths. Its inline checks did not cover every report/product
binding. Acceptance therefore depends on the separate reviewed strict replay,
which requires exactly five qualified build policies and ten unique policy/profile
receipts, normal executable arguments, matching actual build metadata and Node
version, exact workload descriptors, effective connection counts and profiles,
all response counters, normal exits, per-process snapshots and reopened integrity.

The independent replay proves product/input identity and exact database state.
HTTP status/body/header and public-read qualification are performed by the pinned,
tested harness. Raw public-read responses are not independently replayed here.
Do not upgrade that distinction into a stronger evidence claim.

All 3,399 Rust/Cargo inputs and the retained C++ product/source inputs remain
unchanged. No backend is retired or selected as the final strategy by correctness
alone. The complete performance goal, broader workloads and platform parity remain
open. Explicit WAL does not change the ordinary default storage policy.

## Next comparison boundary

Journal mode is persistent database state; see the official
[SQLite journal-mode contract](https://www.sqlite.org/pragma.html#pragma_journal_mode).
Formal profile comparisons must prepare the same selected mode before either
child's measurement clock, close the fixture owner, and retain that boundary.
Application connection setup and verification remain inside ordinary startup.
These measurements describe cold source compilation against a provisioned database,
not the cost of migrating a database from DELETE to WAL or dropping OS caches.

The fresh formal comparison uses the original synchronous Node database mode,
so a change in worker overhead cannot be credited to VJ. Both profiles are measured
with fresh inputs across all five strategies, separate startup/read/write cohorts,
ten alternating VJ/Node pairs, the original workloads and concurrency 16. Keep
historical results and failures attached to their original generations.

## Retained evidence

[Sealed write qualification](../plan/evidence/cpp-node-storage-write-qualification-2026-10-04/) (unavailable)
contains component output, commands, raw reports, input manifests, review disposition,
strict replay and per-cohort state/filesystem checks. It contains 75 files and
14,402,713 bytes. Actual harness-owned database paths are recorded in reports;
database binaries are not embedded. Reproduce using fresh evidence/output roots.
