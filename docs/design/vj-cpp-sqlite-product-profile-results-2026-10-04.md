# C++ Product Storage Profile Qualification

Status: integration implemented; five-product correctness qualification passed.
No new startup, throughput or latency result is published.

## Implemented ownership

The C++ run command parses leading `--sqlite-profile=auto|rollback-full|wal-full-local`
once, before frontend initialization. Malformed, duplicate, missing-source and
special-mode uses reject; selected profiles cannot be silently passed to a shell
named script. Source/application arguments retain their boundary. The runner
accepts the typed profile, rejects invalid enum values before execution and passes
one immutable configuration to the common database service used by all strategies.

Normal database-open diagnostics print verified journal, synchronous level,
automatic checkpoint threshold and ephemeral status. They copy immutable pool
metadata under its lifetime lock without SQLite I/O. Explicit WAL uses the
qualified WalFullLocal open boundary; `auto` still resolves to RollbackFull until
the WAL product and equivalent performance gates pass. Default WAL is not claimed.

## Current evidence

Fresh evidence lives in `docs/plan/evidence/cpp-sqlite-product-profile-2026-10-04/`.
The four native options/connection/service/lifecycle tests passed. The final
parser correction also passed its standalone CTest, including profile-only and
profile-plus-no-cache rejection. C++ review approved the corrected integration.

The retained native ReleaseFast product passed three initial ordinary-run gates:
explicit auto on a memory workload, explicit WAL memory rejection, and missing
source rejection before default-script dispatch. These are smoke results, not
five-product or file-storage qualification. The receipt pins the executable hash.

All five serialized ReleaseFast builds completed and were retained. Ordinary
`build-info` confirms each selected strategy. The build driver checks 85,507 frozen source inputs
before/after each build, retains complete product inventories and separates
build, launch and retention failure statuses. All 3,399 Rust/Cargo inputs match
the prior sealed generation. Build and invocation journals retain terminal zero
statuses and complete product hashes.

Both qualification invocations completed with exit zero: 180 ordinary source
checks and 45 storage-profile checks passed across all five retained products.
The file-storage checks verify FULL/config
diagnostics, exact persisted rows `[1, 2, 4]`, rollback, actual journal and integrity
after normal process exit. The Python post-exit validator version is disclosed;
the product's pinned SQLite identity has a separate ordinary-source gate.
Every source/product identity was checked again; optimized Python is rejected
so it cannot silently bypass assertions. All four file-storage cases per strategy
(default, auto, explicit rollback, explicit WAL) preserved `[1, 2, 4]` and passed
integrity_check after normal exit. All five rejection cases per strategy passed.
The source templates, executed argv, outputs, exit statuses, validator version
and persisted data are retained in the validation receipts.

## Remaining acceptance

After qualification, run a fresh Node/VJ WAL + FULL application matrix with
equivalent data, transactions, responses and durable completion. Publish absolute
values, variation and pair ratios for all five strategies. The older DELETE
matrix's trace-JIT write p95 outlier remains unresolved. Plain default `vj run`
performance requires separate verification after any future auto-policy rollout.
