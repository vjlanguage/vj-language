# C++ fixed SQLite dependency qualification

Status: dependency-only candidate. Component tests, all native tests, five ordinary
ReleaseFast product builds and all 180 source gates pass. Equivalent performance
measurements remain pending. Rust and Cargo are unchanged. WAL is not activated
by this change.

## Change and authenticated inputs

Replace the four amalgamation distribution files with the unmodified official
SQLite 3.53.4 release. The existing CMake and Zig build owners retain the same source
paths. The prior 3.45.2 files and accepted products are preserved as controls.
The compiled SQLite translation unit is `src/vendor/sqlite/amalgamation/sqlite3.c`;
its companion headers describe the same 3.53.4 release. The updated `shell.c`
belongs to the distribution but is not compiled by these product build owners.
The remaining canonical sources in
`src/vendor/sqlite/src/` and the root `src/vendor/sqlite/VERSION` remain historical
3.45.2 reference material. They are not compiled by these product build owners.
The parent vendor directory therefore contains both the updated linked
amalgamation and the older canonical references; its root VERSION does not
describe the linked library. Current linkage and archive hashes are recorded in
`src/vendor/sqlite-amalgamation-source-identity.json`.

The official source and amalgamation archives were SHA3-256 checked against the
retained [official download catalog](https://www.sqlite.org/download.html).
The C API version number is 3053004; the distribution filename uses 3530400.
Both are version 3.53.4 under different numbering schemes. An initial preparation
assertion confused them and failed before production files were written; its
correction record and original-file snapshots are retained.

A private Node v24.21.0 ARM64 comparator was downloaded from the official HTTPS
release archive and SHA256 checked against its published SHASUMS256.txt. No
claim of detached-signature verification is made. Its actual runtime SQL source
ID matches the official tagged SQLite header and the VJ candidate exactly:

```text
2026-07-24 19:02:57 bf7c7f30031888f4e796e429ab3978879485813aaca6f641c7b33e4e09459bcc
```

The default system Node installation is unchanged. This new comparator has not
completed the ordinary application equivalence gates or scored load matrix.

## Completed gates

- Five database component tests pass: linked version/source identity, worker
  queue, connection semantics, statement ownership and statement cost records.
- All 70 configured C++ native tests pass, with zero failures or skips. Independent
  JUnit replay checks the exact configured test-name inventory.
- The new identity gate compares header, linked C API and runtime SQL identity,
  requires THREADSAFE=1 and verifies WAL has not been compiled out.
- All five ReleaseFast products are retained with complete hash inventories. Their
  `build-info` output independently verifies each execution strategy flag.
- All 180 ordinary-source gates pass (36 fixtures per strategy), including five
  actual SQLite SQL identity gates. Independent replay checks exact fixture
  coverage, success/error markers, exits, source hashes and product inventories.
- C++ source and provenance changes, identity fixture and acquisition drivers
  have been reviewed. Command receipts retain terminal exit status; output
  freshness and failed/timed-out build records are enforced.

These gates establish component correctness and dependency identity. They do not
prove new product performance, WAL recovery or power-loss durability.

## Product and performance gates

All five execution policies were built through ordinary guarded product commands
with `-Dcpp-solution=<policy> -Doptimize=ReleaseFast`. Each retained product and
its hashes are separate. All 36 ordinary `vj run` source fixtures per policy
(180 total), including actual SQLite runtime identity, pass. These are product
correctness gates, not comparative performance measurements.

Then create a fresh product/comparator/workload freeze and measure the unchanged
DELETE profile separately from the subsequent FULL-sync WAL candidate. Compare
the preserved old/new C++ dependency generations, and qualify the new Node
comparator. Dependency upgrade effects must not be attributed to WAL.

Current candidate startup, throughput, p95, CPU per valid response and memory
ratios are **unknown**. Previous 13.1-million-response results belong to the
preserved pre-upgrade generation. Its AOT p95 failure remains unresolved; this
upgrade does not retrospectively explain it. The
[durable-storage decision](vj-cpp-sqlite-durable-storage-owner-decision-2026-10-04.md)
still requires public profile ownership, attachment rejection, checkpoint/close
semantics, independent-connection and recovery gates before WAL integration.

## Evidence

[Retained acquisition and verification](../plan/evidence/cpp-sqlite-fixed-upstream-qualification-2026-10-04/) (unavailable).
Component and full-native command receipts, source guards, exact test inventory,
JUnit files and independent results are separate from product/performance claims.
