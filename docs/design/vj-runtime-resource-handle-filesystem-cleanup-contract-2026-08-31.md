# VJ Runtime filesystem handle cleanup contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This contract records the filesystem slice of P3-02's deterministic cleanup
work. It does not claim that the other externally-owned resource classes have
completed their cleanup paths.

## Native filesystem registry

`native_fs_register` registers the native runtime shutdown hook before a
`NativeFsHandleRecord` enters the registry. The existing
`fs_handle_cleanup_impl` function is the registry owner for abandoned file and
directory handles:

1. It takes the filesystem registry mutex.
2. It releases each record through `native_fs_release_record`, which closes a
   file stream or directory iterator exactly once.
3. It deletes every record and clears the registry.
4. Repeated cleanup is idempotent.

After runtime cleanup, an old token is absent from the registry. The public
`isOpen` and close operations therefore reject it rather than dereferencing a
freed owner. The path itself remains reusable by a newly acquired file
handle. No global release API or automatic reopen behavior is introduced.

## Required evidence

The focused native ABI test covers an unclosed file, runtime cleanup,
stale-token rejection, reopening the same path, explicit close of the reopened
file, removal of the temporary path, and repeated runtime cleanup. Existing
source-backed VM and separately built native filesystem Result fixtures cover
the positive open boundary and invalid-handle negative boundary.

The remaining P3-02 cleanup work covers sockets, processes, databases, FFI,
tasks, workers, watchers, and debug-server resources separately.
