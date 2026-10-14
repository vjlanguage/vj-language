# C++ SQLite fcntl observer qualification results

Status: external observer implemented and qualified on ARM64/macOS. Five retained C++ product constructor/restoration checks pass. Full application capture and root-cause attribution remain pending. No runtime improvement or performance score.

## Implemented observation boundary

The external library retains the previously qualified fsync, pwrite, close, ftruncate and unlink interposition. It adds typed fcntl forwarding through SQLite's shared unix-backend system-call table, including sibling unix VFS instances. This is not global libc fcntl interposition.

Only the exact executable-owned SQLite 3.53.4 source identity and unix VFS version 3 with the required methods can install the replacement. Node's unadmitted system-library symbol remains unhooked and receives no SQLite API calls. Schema 4 exposes fcntlHook and sqliteVersion in the opening record. Operation 6 stores the command in offset and uses zero bytes.

Audited commands are F_GETFD, F_SETFD, F_GETLK, F_SETLK, F_SETLKW and F_FULLFSYNC. Each original call runs once with the audited arguments and preserves return values, output mutations and errno. Unsupported commands reject acquisition before guessing an ABI. The callback gate covers entry before metadata classification through return, including unrelated files. Installation and restoration also require externally established owner quiescence because SQLite's table itself is unsynchronized. Process lifetime only is supported; the observer is not a dynamically unloadable runtime component.

VFS discovery may initialize SQLite before main. Initialization, observation buffers and all callback overhead are diagnostic costs. No acquisition using this library can score performance.

## Qualification evidence

| Gate | Result |
| --- | --- |
| C++ warning-as-error library and fixture builds | Passed |
| Unmodified official SQLite fixture object | Built with the pinned 3.53.4 amalgamation |
| Plain/injected functional comparison | Exact defined results, errno and persisted bytes match; release clocks are retained separately |
| Target syscall inventory | 331 calls; existing 216 file/directory calls plus 115 fcntl calls |
| fcntl command inventory | GETFD 2, SETFD 2, GETLK 102, SETLK 6, SETLKW 2, FULLFSYNC 1 |
| Concurrent fcntl queries | Five native thread identities with counts 2, 25, 25, 25, 25 |
| File flags and lock query output | Defined fields and return values checked |
| Invalid lock and lock contention | Original EINVAL and EAGAIN preserved |
| Cross-process blocking lock | Captured call starts before child release and ends afterward; elapsed call interval at least 15 ms; errno preserved |
| Unrelated file | VFS query forwards correctly and is absent from target records |
| Unsupported command | Expected SIGABRT with explicit reason; no completed ledger |
| Capture integrity | Strict schema, file identities, monotonic nesting, count, capacity and same-thread nonoverlap pass |
| Qualification process ownership | Dedicated process group terminates without residual processes; source-bound receipt passes |
| Five C++ product lifecycle checks | Ordinary --version output unchanged; hook installed and restored, complete zero-call ledger |
| Node lifecycle check | Output unchanged; explicit fcntlHook=false and sqliteVersion=0 |
| Product/source/Rust guards | Unchanged |

The blocking fixture demonstrates an elapsed call interval spanning a held process lock. It does not prove that every nanosecond was exclusive kernel lock waiting; scheduling and observation can contribute. The fixture is not an application benchmark. The six product checks qualify only constructor/restoration behavior, not HTTP, database or shutdown acceptance for the full application.

## Review corrections and retained attempts

The initial builds passed but were not executed after review found qualification gaps: a started flag alone could mistake a descheduled worker for a blocked lock call; complete defined query fields and blocking errno were missing; shared unix-table scope needed clarification. The initial source/build closure is retained under build-attempts/initial-review/. The revised fixture and strict ledger verify the observed interval and complete semantic fields.

Review also found that a driver-only outer timeout could leave compiler/fixture/helper descendants alive. The wrapper now owns a dedicated process group, performs bounded termination and refuses a pass if residual processes existed after driver completion. The final run exits normally with the group absent. Two scoped C++ review passes cover the corrected sources and the execution wrapper; clang-tidy and cppcheck are unavailable and are not reported as passing.

## Next actual application gate

Use a fresh evidence generation and the exact qualified library/input closure. Extend acquisition and independent replay to require schema 4, explicit per-lane hook admission, the operation-6 command inventory and combined interval accounting. Keep original Node execution, FULL durability, response and persisted-state validation, ordinary source startup and complete static checking. Hook asymmetry means all captured timings remain unscored.

Do not count nested intervals twice. File-lock/full-sync data does not cover all remaining VFS work: open, pread/read, metadata operations, SQLite internal mutexes and scheduling can still explain residual wall. Keep those gaps explicit and inspect the combined worker timeline before choosing another observation boundary or a runtime change. Fresh processes cannot retrospectively identify the older scored p95 failure or 74.422 ms worker interval.

## Product placement and provenance

Backend benefit is correct persisted-write wait attribution. Agent verification gains executable/source identity, typed forwarding, explicit lifecycle and retained failure evidence. Placement is external diagnostic tooling and its fixture; no language capability, permanent runtime adapter, default selector or Rust change is introduced.

Evidence: docs/plan/evidence/cpp-sqlite-fcntl-observer-qualification-2026-10-04/. observer-qualified.json records source inputs, binary identities, raw fixture ledger and results. observer-qualification-command.json binds the terminal execution to its exact driver and summary. product-admission-commands.json and product-admission-results.json retain all twelve plain/injected --version processes. The final fixture source is copied into the archive.

Qualification summary SHA-256: `3029958806437c21fe63b36f9ca1c75ec64ddd947eadbca204eafff2ee99ec99`.

The broader goal remains active. Existing five-policy application scores, including the unresolved individual p95 gate failure, are unchanged. Default CLI selection, valid-artifact warm startup and broader workload/platform acceptance remain open.

## Journal protection and seal

Before sealing this stage, inherited credential-bearing environment records in two command journals were replaced with allowlisted records. Exact originals are authenticated and encrypted outside the repository; source, binaries, qualification summary and fixture ledger are unchanged. The substitution manifest and verification report are included in the 98-file, 19,423,123-byte seal. See [the evidence environment policy](vj-evidence-environment-recording-2026-10-04.md). Historical seals in three earlier stages now require the explicit authenticated substitutions documented there.
