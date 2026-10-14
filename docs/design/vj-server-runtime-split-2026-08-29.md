# VJ server runtime split

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Status

Active architecture contract. This document records the dependency direction
required before `vj-server` can be a production server host.

## Observed root cause

The installed macOS Debug artifact currently has these relevant edges:

```text
bin/vj -> libvj_core.dylib
lib/vj/libvj_network_backend.dylib -> libvj_core.dylib
```

`libvj_core.dylib` is a full compiler host: parser, semantic analysis, IR,
code generation, build tools, REPL, VM, and runtime are co-located. A new
server executable that merely loads the existing network backend would still
load the compiler host on its first `net.listen()` call. That is not a server
runtime split.

Desktop graphics/audio has already been removed from this eager core closure:
`std.host` is a stable facade and raylib is the authenticated optional module
`lib/vj/libvj_host_raylib_backend.*`. The same dependency discipline applies
to the application runtime split.

## Target library graph

```text
vj (development CLI)  -> compiler core -> application runtime
vj-server             -> application runtime
network backend       -> application runtime
desktop host backend  -> application runtime
```

The application runtime owns bytecode loading and verification, VM creation,
standard-library registration, event-loop draining, and the shutdown control
plane. The process host supplies the unique shutdown-state provider, which is
injected into optional backends, so a statically linked CLI runtime and the
dynamic application runtime cannot observe different signal state. It also owns the
stable native-value ABI. It must not own source parsing, semantic analysis, IR
construction, bytecode emission, native code generation, package resolution,
REPL, build commands, or compiler-service state.

The compiler core owns those development and build capabilities and depends on
the application runtime. No runtime module may depend on compiler core.

## Completed decomposition checkpoints

The first dependency cut is complete: `BCModule` destruction no longer calls
the IR API directly. Retained IR is now a compiler-installed optional payload
with a compiler-owned destroy callback. Consequently, a bytecode artifact
runtime can own creation, deserialization, verification, and destruction of a
linked `.vjbc` file without linking `ir_module_destroy`.

`build/compiler_core.zig` exposes this boundary as
`addCompilerCoreBytecodeRuntime`. It contains bytecode artifact support only;
the bytecode emitter and retained-IR attachment remain compiler-only. The
native-tier regression still proves retained IR stays valid after the compiler
owner releases its reference. This is a prerequisite, not evidence that the
application-runtime dynamic library or the network-backend dependency cut is
complete.

The second dependency cut is now implemented for the supported POSIX build:
`libvj_application_runtime` owns the VM, GC, event loop, application standard
library, bytecode artifact read/verify lifecycle, shutdown control plane and optional
backend loader. `libvj_core` owns the compiler frontend and bytecode emission,
then links the application runtime. Source hot reload remains in core because
it intentionally owns parser/semantic/IR compilation; it is not loaded into a
linked application host.

The installed macOS Debug graph was verified as:

```text
bin/vj -> libvj_core + libvj_application_runtime
libvj_core -> libvj_application_runtime
lib/vj/libvj_network_backend -> libvj_application_runtime
```

The network backend has no `libvj_core` load command, and a real Express
`net.listen()` source-development smoke passed through that graph. The updated
`check-server-core-dependency-boundary` gate also checks that the application
runtime contains no eager desktop GUI/audio framework and that the network
backend has the required one-way dependency.

The standalone path is also proven with a real linked VJBlog artifact. The
`check-vj-server-linked-vjblog` gate asks the compiler service for a linked
`api.vjbc`, launches `bin/vj-server` rather than `bin/vj`, and waits for the
real `/health` endpoint. The server host accepts an explicit
`--package-root <path>` argument and injects that package location before the
artifact enters the VM; the gate removes `VJBLOG_PACKAGE_ROOT` from the
server's inherited environment to prove the host contract. Linked artifacts
do not have a source-file directory that can be treated as the installed
VJBlog package root. The gate checks the server dynamic-library boundary
(`application runtime` present, `compiler core` absent), terminates only the
compiler service it created, and removes its exact temporary runtime/cache
directories.

`VJ_STARTUP_TRACE_FILE` now works identically for `vj` and `vj-server`. A
linked host emits `artifact.load`, `vm.create`, `module.initialize`,
`top-level.begin`, and the network loader's `listener.ready` event.
`top-level.run` is emitted only after the top-level application returns; for a
server, that is a shutdown measurement and not a startup milestone. This gives
the startup gate phase evidence instead of a single wall-clock number. The
time before `main` (process creation and the OS dynamic loader) remains an
external-launcher measurement by definition; it must not be mislabeled as VM
or bytecode work.

Linked VM listeners also emit `reactor.vm_owner` after entering the native
owner loop. In this mode libhv keeps IO callbacks and transport records off the
VM, while the original VM thread performs dequeue, VJ closure dispatch, ready
task pumping, and microtask checkpoints. This replaces the interpreted
Express `while`/poll loop without allowing a foreign transport thread to call
into a VJ closure. AOT executables retain their separate integrated native
callback mode.

Database migration and first-admin provisioning are control-plane work, not
request-serving work. `vjblog/migrate.vj` performs that mutation explicitly.
`vjblog/api.vj` only validates a versioned ready schema and fails with an
actionable migration instruction otherwise. Local launchers first try the
server path and execute migration only when its explicit unprovisioned-schema
exit status is returned, so repeat local starts remain on the fast path while
a deployed `vj-server` can bind without running DDL or a bcrypt hash.

## Required acceptance evidence

1. `vj-server <linked-application.vjbc>` starts a real VJ Express listener
   without source parsing, semantic analysis, IR generation, or bytecode
   emission. The linked-VJBlog gate proves this against `/health`.
2. The server network backend links the application runtime, never compiler
   core.
3. The application runtime dynamic dependency list contains no desktop GUI or
   audio framework. Desktop functionality remains available only after an
   explicit `std.host` call loads its authenticated backend.
4. The normal `vj` CLI and existing VJBlog source-development workflow retain
   their current behavior.
5. Startup reporting separates executable/dynamic-loader time, bytecode load,
   VM creation, module initialization, and listener readiness.

## Non-goals

This split does not serialize a live VM heap, database connection, or listening
socket. A startup snapshot is a later, versioned artifact format layered on
top of the minimal application runtime.
