# C++ SQLite Native Close Failure Qualification

## Scope

This stage qualifies the production pool cleanup outcome protocol using genuine
SQLite close failures. It changes test fixtures only. The product remains
DELETE + FULL; WAL activation and explicit PASSIVE close checkpoint handling
remain pending. No startup or throughput improvement is claimed.

## Mechanism and source basis

A test-only statically registered SQLite extension prepares an unowned `SELECT 1`
statement and installs a CLOSE trace. In SQLite 3.53.4, `sqlite3Close` invokes the
trace before checking outstanding statements. The first close therefore returns
`SQLITE_BUSY`. The second trace finalizes the retained statement, allowing the
production cleanup owner's retry to release the actual native handle.

The fixture uses public SQLite APIs and adds no production selector or alternate
execution path. Its callback lifetime extends through worker join. A condition
variable can pause the first close, making observer abandonment deterministic.

References:

- [Automatic static extensions](https://www.sqlite.org/c3ref/auto_extension.html)
- [Trace interface](https://www.sqlite.org/c3ref/trace_v2.html)
- Local qualified amalgamation: `src/vendor/sqlite/amalgamation/sqlite3.c`,
  `sqlite3Close`, beginning at line 188637.

## Covered behavior

The connection test covers three real pool outcomes:

1. Acknowledgment retains BUSY in the closed capability, with no registry error.
2. Abandoning the observer after native closure transfers BUSY exactly once.
3. Abandoning the observer while native closure is paused transfers BUSY exactly
   once after cleanup completes.

Each outcome verifies two native close attempts, cleanup on a different thread,
zero remaining reservations, and the expected aggregate failure count.

The task service test additionally verifies:

- Ordinary `DbClose` rejects its source Task with the retained cleanup error;
  subsequent service shutdown does not report an already acknowledged error.
- A close Task is demonstrably pending while the first native close is paused.
  The fixture then releases native cleanup without pumping the host loop. Service
  shutdown rejects the unpublished Task and reports the unobserved BUSY error.

The initial service fixture lacked a pause and could settle during submission.
Review found this scheduling hole. The final test explicitly asserts
`VJ_STATUS_PENDING` before allowing native cleanup to continue. The earlier report
is retained as preliminary evidence and is not the acceptance result.

## Validation

Both affected tests passed 20 consecutive runs each after the synchronization fix.
The connection/pool fixture, connection implementation, and SQLite amalgamation
were also instrumented with Apple Clang ThreadSanitizer. The final run exited zero
with `TSAN_OPTIONS=halt_on_error=1:exitcode=66` and no diagnostics. This is not a
ThreadSanitizer qualification of the complete task service or runtime.

Reproduction:

```sh
cmake --build zig-out/qualification/cpp-sqlite-storage-config-2026-10-04 \
  --target vj_cpp_sqlite_connection_test vj_cpp_database_task_service_test -j 2
ctest --test-dir zig-out/qualification/cpp-sqlite-storage-config-2026-10-04 \
  -R '^(cpp-sqlite-connection|cpp-database-task-service)$' \
  --repeat until-fail:20 --output-on-failure
```

Evidence: `docs/plan/evidence/cpp-sqlite-native-close-failure-2026-10-04/`.
The completed repeat-command receipt is preserved separately in
`docs/plan/evidence/cpp-sqlite-native-close-failure-2026-10-04-repeat-command.json`;
CTest JUnit records only the final iteration of each repeated test. The receipt
includes the exact command, terminal exit status and a labeled output excerpt.
Rust/Cargo preservation is checked against the fixed upstream qualification
manifest; no Rust implementation change is authorized by this stage.

## Remaining gates

This stage does not qualify two consecutive native close failures and fail-stop,
SQLite allocation failures during partial open, checkpoint I/O error outcomes,
shutdown while a native close is still blocked, crash recovery, or WAL product
rollout. The five Release strategies require rebuilding and equivalent measurement
before any prior performance result can apply to the integrated product.
