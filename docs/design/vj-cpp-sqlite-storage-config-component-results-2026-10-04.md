# C++ SQLite storage configuration: component results

## Status and scope

The C++ connection, pool and worker-open request now carry `SqliteStorageConfig`.
The previous integer-timeout connection and pool signatures are removed, and
their C++ callers are migrated. The database task service explicitly requests
`RollbackFull`. Product WAL selection and worker-owned finalization are not yet
implemented. This is component qualification, not a performance result or a
resolution of the scored AOT write-latency failure.

The five previously measured product executables and their sealed reports are
preserved. Their scores do not qualify the modified source in this stage.
The frozen source-manifest comparison found no differences in its 3,399 Rust
source and Cargo files; the exact scope is recorded in the evidence.

## Implemented behavior

- Configure extended result codes and the busy timeout before storage setup.
- Verify DELETE for file-backed `RollbackFull`, MEMORY for private `:memory:`,
  FULL synchronization (SQLite value 2), and disabled WAL autocheckpoint for those
  profiles.
- For `WalFullLocal`, reject private memory databases and unsupported platforms.
  On ARM64/macOS require the native Unix VFS, a regular database file on local
  APFS, effective WAL, FULL synchronization and a 1,000-page autocheckpoint.
  Recheck the device/inode and storage qualification after setup.
- Fully consume and finalize setup statements before installing the request
  authorizer or publishing the connection. A refused mode fails open without a
  fallback profile.
- Keep an immutable effective-storage snapshot for component inspection.
- Deny request PRAGMA, SAVEPOINT, ATTACH and DETACH. Transaction control remains
  restricted to the trusted service operation.

The path/identity checks are admission checks, not protection against every
filesystem race or proof of crash durability on arbitrary storage.

## Verification

A fresh Debug CMake build compiled the connection and its current product-runner
consumer. Six selected CTest cases passed with no failures or skips:

| Test | Coverage |
| --- | --- |
| `cpp-sqlite-connection` | Effective MEMORY/DELETE/WAL settings, independent WAL snapshot isolation during writer commit, exact persisted rows `[7, 8]` after close/reopen, invalid profile/memory WAL/directory rejection, ATTACH and VACUUM INTO rejection without destination files, existing statement/transaction behavior |
| `cpp-sqlite-worker-queue` | Migrated typed worker-open requests and worker admission behavior |
| `cpp-sqlite-statement-owner` | Two intercepted C++ setup-allocation failure stages with unchanged SQLite retained-memory count after cleanup; existing four statement-allocation failure stages |
| `cpp-sqlite-statement-owner-profile` | Existing statement-retention budget and binding-failure diagnostic assertions |
| `cpp-database-resource` | Existing database capability lifecycle regression |
| `cpp-database-task-service` | Existing task-service regression with the explicit rollback profile |

The final JUnit inventory, executable hashes and source hashes were checked
independently. Preliminary reports remain in the stage and do not establish
coverage for the later exact-persistence assertion.

Reproduce the build with:

```sh
cmake -S engine/cpp -B zig-out/qualification/cpp-sqlite-storage-config-2026-10-04 \
  -DCMAKE_BUILD_TYPE=Debug -DVJ_EXECUTION_SOLUTION=cpp-native-baseline \
  -DLLVM_DIR=/opt/homebrew/opt/llvm@18/lib/cmake/llvm \
  -DCMAKE_C_COMPILER=/usr/bin/clang -DCMAKE_CXX_COMPILER=/usr/bin/clang++
cmake --build zig-out/qualification/cpp-sqlite-storage-config-2026-10-04 \
  --parallel 2 --target vj_cpp_sqlite_connection_test \
  vj_cpp_sqlite_worker_queue_test vj_cpp_sqlite_statement_owner_test \
  vj_cpp_database_resource_test vj_cpp_database_task_service_test
ctest --test-dir zig-out/qualification/cpp-sqlite-storage-config-2026-10-04 \
  --output-on-failure --no-tests=error \
  -R '^(cpp-sqlite-connection|cpp-sqlite-worker-queue|cpp-sqlite-statement-owner|cpp-sqlite-statement-owner-profile|cpp-database-resource|cpp-database-task-service)$'
```

## Remaining gates

The memory-profile allocation sweep does not inject SQLite C allocator failures
or file-profile string allocation failures. Crash recovery, forced setup failure,
nonlocal/unsupported-filesystem rejection, other platforms and product lifecycle
qualification remain pending. The APFS test ran on the current ARM64/macOS host;
it does not qualify every local filesystem.

Next replace the pool/service cleanup owner according to the reviewed lifecycle
contract. WAL must not enter the normal product path while lease retirement can
perform rollback or close on HostLoop. After lifecycle and recovery gates pass,
wire the normal product profile and rebuild all five policies for equivalent
Node.js comparisons. No gain is assigned to this component before that comparison.

[Lifecycle contract](vj-cpp-sqlite-storage-lifecycle-contract-2026-10-04.md).
[Component evidence](../plan/evidence/cpp-sqlite-storage-config-2026-10-04/component-qualification.json) (unavailable).
[Final JUnit report](../plan/evidence/cpp-sqlite-storage-config-2026-10-04/final-component-junit.xml) (unavailable).
