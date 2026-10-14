# VJ Runtime process handle cleanup contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This contract records the process/channel slice of P3-02 deterministic cleanup.
It does not claim completion for the other externally-owned resource classes.

## Native process registry

Successful `process_spawn` and `process_spawn_channel` operations register the
native runtime shutdown hook before admitting a `NativeProcessRecord`. The
`process_cleanup_impl` registry owner then:

1. Takes the process registry mutex.
2. Reaps an exited child or terminates and reaps an abandoned child.
3. Closes an owned channel descriptor exactly once.
4. Marks the record closed, clears its process id, and removes all records
from the registry so their unique owners are destroyed.

The process registry mutex and container are process-lifetime owners allocated
for this `atexit` cleanup boundary. They outlive C++ static destruction so the
cleanup callback cannot lock or clear already-destroyed function-local static
storage.

`process_close_impl` shares the same locked release helper. Runtime cleanup
is idempotent, and a stale token cannot access a channel, be treated as a live
process, or trigger a second close after the registry is cleared. No shell
fallback or global release API is introduced.

## Required evidence

The focused native ABI test spawns an abandoned `/bin/cat` channel, runs
runtime cleanup, checks channel/process/stale-close rejection, and repeats
cleanup. Existing source-backed VM and separately built native process
positive, negative, and shell-rejection matrices remain passing.

The remaining P3-02 cleanup work covers database, FFI, tasks, workers,
watchers, and debug-server resources separately.
