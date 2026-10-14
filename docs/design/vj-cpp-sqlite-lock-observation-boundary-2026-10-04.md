# C++ SQLite lock observation boundary

Status: source and binary capability admission complete; scoped hook implementation and qualification pending. No runtime fix or performance score.

## Evidence that changes the next action

The complete preceding client/server/syscall acquisition leaves 13.686 ms of one 14.064 ms trace-JIT worker interval uncovered after observed call wall and bounded observer time are subtracted. Other native worker intervals spend most elapsed time inside unlink, pwrite or fsync. The earlier scored p95 failure and older 74.422 ms worker interval remain unresolved; new processes cannot retrospectively establish their causes.

Darwin DTrace enumeration requires additional privileges in this environment. No permission or system-protection change is selected because user-space admission succeeds.

An external C++ constructor resolves SQLite symbols without invoking them. Each of the five retained C++ strategy binaries owns its sqlite3_vfs_find, sqlite3_libversion_number and sqlite3_sourceid symbols. Node resolves these names to /usr/lib/libsqlite3.dylib. Symbol name equality is therefore insufficient to identify the comparator's node:sqlite instance.

A separately reviewed admission constructor compares the symbol's canonical dladdr image with canonical _NSGetExecutablePath before any SQLite call. All five C++ executables pass and return the unix VFS at iVersion 3, with xSetSystemCall, xGetSystemCall and xNextSystemCall present and an existing fcntl entry. Node is rejected without SQLite invocation. All 18 discovery/admission processes exit successfully, and injected version stdout/stderr match their six plain controls. Pinned retained product, implementation and Rust hashes remain unchanged.

Capability admission calls sqlite3_vfs_find before main and may initialize SQLite early. This is an unscored diagnostic cost. No hook was invoked or installed. It does not establish hook correctness, benchmark equivalence or a performance improvement.

## Mechanism comparison

| Mechanism | Disposition | Reason |
| --- | --- | --- |
| Global variadic fcntl interposition | Reject for this probe | Unrelated Node, loader and application calls use different argument types. Generic forwarding risks ABI or errno changes. |
| SQLite VFS system-call replacement | Select for C++ diagnostic implementation | Exact executable ownership and versioned optional methods are admitted; only SQLite's audited call shapes require forwarding. |
| Node hook through RTLD_DEFAULT SQLite symbol | Reject | The resolved owner is a system library; the active node:sqlite implementation is not established. |
| DTrace kernel entry/return observation | Unavailable without external privileges | Preserve the failed probe result; pursue the admitted user-space boundary first. |
| External thread stack/state sampling | Complementary evidence | Required to investigate uncovered scheduling or mutex waits; sampled stacks do not measure exact exclusive interval cost. |

[SQLite's official VFS contract](https://sqlite.org/c3ref/vfs.html) makes the system-call interfaces optional and version-dependent. [Apple's fcntl contract](https://developer.apple.com/library/archive/documentation/System/Conceptual/ManPages_iPhoneOS/man2/fcntl.2.html) distinguishes lock operations, blocking lock operations and full synchronization. The retained vendored os_unix.c is the authority for the exact compiled SQLite call shapes; audit the effective amalgamation and compile flags before implementing the hook.

## Scoped diagnostic contract

1. Pin the product, SQLite source/header, build configuration, workload, fixture and observer identities. Admit the same executable image and runtime SQLite identity before touching a VFS.
2. Require VFS version 3 and non-null system-call methods. Obtain and retain the original fcntl function before installing a scoped replacement. Do not modify unrelated VFS functions or product code.
3. Enumerate every fcntl command reachable in the effective SQLite build. Decode only its declared argument type; invoke the original exactly once with unchanged arguments. Do not inspect or modify user buffers unnecessarily. Unknown commands invalidate acquisition rather than guessing their ABI.
4. Preserve the original return value, output buffer mutations and errno. Qualification must cover success, failures, lock queries, lock acquisition/release, blocking behavior where enabled, full-sync forwarding, unrelated files and concurrent SQLite callers.
5. Use bounded records and explicit admission/completion gates. Record PID, native thread identity, monotonic call/observation boundaries, thread CPU, command, result, errno and database file identity. Retain failures. Reject drops, unknown target paths, active calls at shutdown, repeated completion and incomplete worker coverage.
6. Restore the original system-call function only after lifecycle safety is established. No observer callback or buffer may outlive its storage. Early SQLite initialization, hook installation and observer overhead must remain explicit diagnostic costs.
7. Combine locks/full-sync with the existing syscall/worker boundaries without double-counting nested intervals. Same-PID temporal containment is not HTTP request mapping. Keep uncovered time explicit and obtain thread scheduling/state evidence where needed.
8. Run fresh equivalent ordinary source application diagnostics, keeping FULL durability and exact persisted-state validation. The Node path remains original and unhooked unless its own instance is independently admitted. Asymmetric observation cannot score comparative performance.
9. Select a runtime ownership or scheduling change only after the combined evidence identifies its removable cost. Removing owner handoff alone cannot eliminate elapsed time already inside worker execution. Do not weaken durability, batch unrelated commits or introduce a benchmark-only product path.

## Product scope and remaining acceptance

Backend benefit is trustworthy persisted-write latency attribution. Agent verification gains explicit image, source, command and lifecycle admission. Placement is external diagnostic tooling; no core language capability, default selector or permanent adapter is introduced. Complexity is a bounded platform-specific observer and its qualification, not a second runtime owner. Rust remains unchanged.

Evidence is retained under docs/plan/evidence/cpp-sqlite-fcntl-boundary-discovery-2026-10-04/. The C++ sources pass warning-as-error builds and independent C++ review. clang-tidy and cppcheck are unavailable; that is recorded rather than reported as a pass. Commands, environments, output comparisons, source/library/product identities and admission outputs are preserved.

The five-policy performance comparison remains authoritative for the fixed application's startup/read/write scores. No score is updated by symbol/VFS admission. The overall goal remains active, including the unresolved p95 failure, default CLI selection, valid-artifact warm startup and broader representative workloads.
