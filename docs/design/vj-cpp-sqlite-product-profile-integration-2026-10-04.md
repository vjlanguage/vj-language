# C++ Product Storage Profile Integration

Status: selected implementation design; product performance is unmeasured.

The C++ `run` command owns `--sqlite-profile=auto|rollback-full|wal-full-local`.
Parse a leading option once before frontend initialization, reject duplicates or
invalid values, and remove only that runtime option from command dispatch. Stop
at the source token so application arguments, including arguments after `--`,
remain application-owned. The option may appear before or after leading
`--no-cache`. It is not an environment or benchmark selector.

Until the five-strategy WAL product and performance gates pass, `auto` resolves
to the existing RollbackFull default. Explicit WalFullLocal enters the already
qualified native open/configuration boundary and rejects memory/unsupported
filesystems. This staged policy is observable and must not claim default WAL.
The later auto rollout requires a separate verified policy change.

Pass a typed product profile through the C++ runner boundary, map once to the
immutable SqliteStorageConfig, and pass that value to DatabaseTaskService.
Every execution strategy uses this same host owner. Source SQL cannot change
the selected journal/durability contract. Invalid typed values reject before
execution. Preserve one connection and the established transaction, cleanup,
error and shutdown owners; do not change workload or durability.

Acceptance: parser tests cover malformed/duplicate flags, ordering and script
argument preservation; native tests prove both typed policies reach actual
open/effective storage; fresh ordinary products prove default and explicit
profiles and invalid-option rejection. Publish effective journal, sync and
checkpoint settings through normal diagnostics before the WAL comparison.
No prior generation's performance results transfer to changed products.
