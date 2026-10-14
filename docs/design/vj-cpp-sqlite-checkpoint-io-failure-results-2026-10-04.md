# C++ Checkpoint Write-Failure Qualification

Status: native component and service error-lifecycle gates passed on macOS ARM64.
This is correctness evidence, not a measured performance improvement. Rust and
Cargo are unchanged. Ordinary product storage still defaults to RollbackFull.

## Owning implementation

`DatabaseTaskService` now owns a const `SqliteStorageConfig`, supplied at
construction and copied into its ordinary worker-open request together with its
own cleanup queue. The default is RollbackFull with a 100 ms busy timeout.
No request SQL, environment shortcut, foreign pool or test-only executor selector
sets the profile. `SqlitePool::Lease::effective_storage()` returns an owned copy
of immutable effective configuration without SQLite I/O or a borrowed lifetime.

The service fixtures use a genuine configured WalFullLocal service to open the
persistent file. They verify effective WAL and FULL through the admitted lease.
Their cleanup outcome therefore belongs to the same service inspected at shutdown.
Normal command-line WAL selection remains unimplemented and is not enabled.

## Real checkpoint fault

The test fixture uses SQLite's native Unix VFS version-3 syscall substitution
interface. It retains the actual VFS and original `pwrite` function. An atomic
one-shot selects the exact main-database device/inode; unrelated files delegate
normally. The callback preserves incoming errno during classification and returns
-1 with EIO for exactly one matching write. No VFS impersonation, sidecar deletion,
manual database repair or synthetic cleanup code is used.

The hook is installed before workers start and restored after all workers join.
A condition-variable pause establishes a pending source close Task before the
injected write finishes. Classification failures, missing injection or extra
injections fail the fixture. These hooks follow SQLite's
[VFS testing API](https://www.sqlite.org/c3ref/vfs.html) and
[I/O-error testing approach](https://www.sqlite.org/testing.html).

## Verified outcomes

| Gate | Observation |
|---|---|
| Actual PASSIVE checkpoint error | Exactly one EIO main-file write; retained extended SQLITE_IOERR_WRITE (778) |
| Native handle retirement | Initial close succeeds; separate checkpoint/native-close/retry codes remain retained |
| Pool explicit acknowledgment | Cleanup reservations return to zero; no unobserved error |
| Pool repeated abandonment | Exactly one failed record transfers code 778 to cleanup outcome |
| Service explicit source close | Close Task rejects; resource retains code 778; shutdown has no unobserved duplicate |
| Service unpublished source close | Paused callback proves Task pending; shutdown rejects Task and retains code 778; repeated shutdown is idempotent |
| Reopen and data | Normal reopened database contains the exact committed value 42 |
| Integrity | Trusted native integrity_check returns exactly ok after hook restoration in pool and service cases |

The service fixture writes its setup data through real admitted pool/lease
operations; it does not qualify a full source application under WAL. Hook faults
and service tests are isolated native processes, not benchmark scores.

## Build, review and tests

The final C++ component build completed. Seven selected database/SQLite regression
tests passed. Connection and service tests each passed twenty consecutive runs
(40 total), including the new acknowledged/unobserved failure scenarios. The
repeat JUnit contains the two final iterations; the retained full repeat stdout
proves all forty passes. The
pool, connection, fault fixture and SQLite amalgamation also passed TSan with
halt_on_error and exitcode 66; output was empty and process exit was zero.
The entire database service is not TSan-qualified by that smaller executable.
C++ owner review approved the scoped changes; diff whitespace checks passed.

The authenticated source snapshot contains 85,504 inputs. Relative to the
retained cleanup-owner generation, four existing C++ inputs changed and one
native test fixture was added. All 3,399 Rust/Cargo input identities are unchanged.
Two initial compile failures are retained: an incorrect existing abandonment API
name and the absent lease snapshot interface. The final build and tests above
follow their correction. Existing unrelated switch warnings are not new failures.

## Remaining acceptance and evidence

This closes the one-shot checkpoint write-failure gate only. Repeated I/O errors,
ENOSPC, allocation failure, crash/recovery, concurrent checkpoint/writer behavior,
complete platform qualification and supported public profile selection remain
separate obligations. Killing a process cannot establish power-loss durability.
WAL rollout and a performance benefit are unproven.

After those gates, rebuild and qualify all five flagged C++ products, then run
fresh ordinary-path equivalent cold/warm startup, read and persisted-write
comparisons. Preserve old/new C++ controls and a Node comparator configured
normally with the same WAL + FULL contract. Historical DELETE scores cannot be
transferred to the changed source generation or credited as a WAL improvement.

`docs/plan/evidence/cpp-sqlite-checkpoint-io-failure-2026-10-04/` retains source
snapshots/hashes, artifact identities, build/test/TSan receipts, exact repeat
output and JUnit reports. CTest emitted relative JUnit paths under its test
build directory; the recorded retention copy preserves those exact files.
