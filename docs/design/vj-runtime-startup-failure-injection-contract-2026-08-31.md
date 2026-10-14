# VJ Runtime Startup Failure-Injection Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This contract closes the P2-02 restore evidence gate for four process-local
failure classes at the prepared-image handoff:

1. a database configured at restore time is unavailable;
2. the restore process has a changed environment;
3. an external listener port is already occupied;
4. initialization fails after opening a listener.

The fixture uses `__vj_deserialize_main` as the only restore-only entry. The
ordinary source/native `main` is a control path and must not execute the
restore-only branches.

## Required observations

For the three failure cases, the fresh process must return non-zero and emit
the runner-owned `Prepared image deserialize-main failed` diagnostic. The
restore trace must contain `startup.restore.external.begin` but must not
contain `startup.restore.external.end`, `startup.restore.listener`, or
`startup.restore.service`. Running the same case twice must produce the same
exit status and stable diagnostic marker.

The changed-environment case is a positive restore: the hook must read the
current process environment and emit `STARTUP_CHANGED_ENV_OK`. A native build
of the same source must remain on ordinary `main` and emit `source-main`.

The unavailable-port case holds TCP port 39123 in an independent process while
the restore runs. The interrupted-initialization case opens TCP port 39124 and
then fails deliberately. After each child exits, the checker must bind the
same port successfully. This is the OS-level no-leak observation; it does not
infer cleanup from a return code or from a source-level close call.

## Ownership rule

`application_runner` owns the restore transaction. A failed deserialize hook
must go through the same VM-destruction cleanup as any other failed run. The
runtime must close DB handles and socket descriptors created during the hook
before the child process returns. No retry, fallback entry point, or
compatibility shim is allowed.
