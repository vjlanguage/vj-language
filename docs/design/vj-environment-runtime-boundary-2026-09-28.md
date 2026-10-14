# Environment Runtime Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Implemented through the ordinary CLI path; application integration and performance remain unverified
Scope: Process environment visibility and mutation for ordinary VJ programs

## Problem

The replacement standard library has no environment module, although real
applications need deployment configuration. The legacy environment module is
not an acceptable implementation contract: it exposes a cache-generation
counter used by legacy application caches, and its writes mutate process-wide
state without defining how that interacts with asynchronous host services.

## Decision

`std.env` exposes four operations:

```vj
export func get(name: string) -> string
export func lookup(name: string) -> string?
export func set(name: string, value: string) -> void
export func remove(name: string) -> bool
```

`get` returns the empty string when the name is absent. `lookup` returns
`null` only when the name is absent; an explicitly empty value is `""`. `set`
updates the current VJ process environment view. `remove` returns whether a
value was present before removal. Empty names, names containing `=` or NUL,
and values containing NUL fail as host errors at the call site.

At executable startup, `ProcessHost` snapshots valid-Unicode variables from the
operating-system environment into an owned map. VJ writes update that map only;
they do not mutate the host process's global environment. All VJ execution and
these operations are serialized on the interpreter owner, so the map needs no
cross-thread lock. A future child-process API must explicitly inherit the
current VJ environment view. Invalid-Unicode OS variables are omitted from
this string-only API.

The snapshot gives the program a stable starting view and avoids process-global
mutation racing with Tokio or native libraries. It also means changes are not
visible to unrelated host code; that ownership rule is explicit rather than an
accidental side effect. Applications needing inheritance must use a future
VJ-owned process capability.

## Mature implementation evidence

Go's `os.Getenv` returns an empty string for an unset key, while
`os.LookupEnv` returns a presence bit to distinguish an unset key from a key
whose value is empty. VJ adopts both call patterns as `get` and `lookup`.
Go's `Setenv` validates keys and reports invalid input; VJ uses the same
fail-fast boundary, with failures propagated as host runtime errors. See the
official [Go `os` package documentation](https://pkg.go.dev/os).

Rust's `std::env::vars` explicitly documents snapshot iteration. Rust 2024
also makes `set_var` unsafe because other threads and libraries may read the
process environment concurrently on Unix-like platforms. VJ adopts snapshot
ownership and avoids mutating process-global state from its multithreaded
host. See [Rust `std::env`](https://doc.rust-lang.org/std/env/index.html) and
the [Rust 2024 edition guide](https://doc.rust-lang.org/edition-guide/rust-2024/newly-unsafe-functions.html).

This design costs one startup copy proportional to the environment size and
does not expose non-Unicode OS values. Environment access is configuration
work, not a request-path optimization target. No performance claim follows
from implementing it.

## Ownership and failure invariants

- One `ProcessHost` owns one environment map for one executable run.
- The initial map is captured before VJ module initialization.
- Reads and mutations execute synchronously on the interpreter owner.
- Missing and present-empty values remain distinguishable.
- Invalid names or values fail explicitly and cannot be silently normalized.
- Mutations do not change the parent process or unrelated native libraries.
- User packages import `std.env`; only the compiler-owned wrapper imports
  `intrinsic.env`.

## Migration and acceptance

1. Implemented: add the `intrinsic.env` ABI with optional-string get,
   void set, and boolean remove signatures.
2. Implemented: capture a per-`ProcessHost` OS snapshot and serialize
   mutations on the interpreter owner.
3. Implemented: add the `std.env` source wrapper and ordinary `vj run`
   process tests for inherited values, missing-versus-empty values, mutation,
   removal, and invalid names.
4. Implemented: the host linker validates exact module identity, ABI version,
   and function signatures before execution.
5. Keep complete VJBlog integration and all performance metrics `Unknown`
   until the remaining application boundaries are migrated and equivalent
   benchmarks pass.
