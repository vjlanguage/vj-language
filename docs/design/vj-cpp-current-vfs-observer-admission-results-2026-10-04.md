# Current C++ VFS observer admission results

Status: accepted version and durable-storage admission; full HTTP capture and
sustained streaming qualification remain pending. No performance gain is claimed.

## Accepted evidence

The [sealed acquisition](../plan/evidence/cpp-current-window-vfs-admission-final-2026-10-04/README.md) (unavailable)
retains eight normally retired processes: four plain/observed version checks,
two ordinary-source C++ storage executions, and two independent pinned Node
readers. The final seal covers 47 files and 286,324 bytes. Independent replay
passes and reconstructs 139 schema-6 calls from the observed storage execution.

The current trace-JIT product admits both typed VFS-open and fcntl hooks with
SQLite 3.53.4. The Node version process admits neither hook. Both C++ storage runs
preserve nullable failure handling, rollback, commit and close behavior. Their
databases contain exactly `[1, 2, 4]`, pass independent integrity inspection and
retain WAL mode. Original data is preserved; pinned Node readers use separate
byte-checked copies. Rust/Cargo and the admitted product identities are unchanged.

Version output is byte-identical. Storage CLI comparison normalizes only the
declared source-path line and four anchored duration fields. Module counts,
labels and application output remain exact. Property checks reject missing or
duplicate success markers and preserve unexpected output as a mismatch.

## Failed attempts and corrections

Both earlier attempts remain sealed with their transcripts and databases:

- The first attempt's Python read-only verifier could not reopen a WAL database
  with absent sidecars in this environment. The pinned Node reader successfully
  read the same data. The underlying SQLite/VFS cause is unestablished. The final
  contract uses a pinned independent reader on separate verified copies.
- The second attempt required whole-CLI byte equality despite generated source
  paths and duration diagnostics. Both application executions completed normally.
  The final contract normalizes only those explicitly declared variable fields.

These are acquisition-contract failures, not established product defects or
performance results. Their evidence is not discarded.

## Remaining boundary

The existing observer retains at most 524,288 calls and writes them at shutdown.
This admission does not qualify a longer HTTP acquisition, explain the earlier
67.711 ms worker interval, or repair the four scored p95 failures.

The [selected sustained observation design](vj-cpp-sustained-vfs-observation-decision-2026-10-04.md)
uses bounded asynchronous full-call streaming with independent call identities,
out-of-order persistence and explicit incomplete evidence on failure. It is not
implemented or qualified. Default, installed and release-product cutover also
remain incomplete; diagnostic admission is not production cutover acceptance.
