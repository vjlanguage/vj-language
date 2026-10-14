# VJ Runtime FFI RAII cleanup contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This contract records the FFI context slice of P3-02 deterministic cleanup.
FFI contexts are VM-local owners; they are not promoted into a global runtime
registry.

`FfiContextGuard` is the maintained move-only RAII owner for a context created
by `ffi_context_create`. Its destructor calls `ffi_context_destroy`, whose
context owner releases loaded libraries, registered types, and bound
functions. Moving transfers the sole context ownership and leaves the source
empty; `reset` releases the previous context before accepting a replacement.

This preserves explicit library/function/signature ownership and does not add
a global release API or a process-shutdown path that could destroy a context
while its VM is still using it.

## Required evidence

The C++20 runtime context registry test now holds its context in
`FfiContextGuard`, registers a custom type, and relies on scope exit for the
complete owned-context cleanup. Public API static assertions continue to
verify that the guard is move-only and non-copyable; the existing FFI suite
covers the underlying context, library, type, signature, and function paths.

The remaining P3-02 cleanup work covers async tasks, workers, watchers, and
debug-server resources separately.
