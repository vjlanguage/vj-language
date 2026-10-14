# VJ Startup Image Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Target-qualified prepared payload, relocatable startup graph restore,
strict build-time preparation API/CLI, and deserialize-main handoff implemented;
source/image equivalence and product rollout remain open

## Purpose

VJ needs a startup artifact that behaves like the useful part of the V8/Node
startup-snapshot model: restore immutable language and application
initialization state, then execute a fresh process-specific entry hook. This is
not a second spelling of `.vjbc`. A `.vjbc` file contains linked bytecode and
initializer metadata; a startup image contains a separately versioned,
validated restore payload.

## Two-phase lifecycle

```text
build-time prepare
  load verified bytecode image
  initialize pure stdlib/application state
  freeze snapshot-safe values and metadata
  write startup image with producer/runtime identity

run-time restore
  validate target, ABI, schema, and content digests
  create a fresh VM and restore snapshot-safe state
  inject argv, environment, package root, clocks, filesystem, database, and sockets
  invoke the deserialize-main entry
  start the listener
```

The deserialize-main entry is mandatory and is named
`__vj_deserialize_main`. It owns all process-local setup and must be safe to
run once after restore. Startup image creation never starts a listener and
never performs database migration.

## Snapshot-safe state

The first version may contain only data with deterministic ownership and no
foreign process resources:

- verified bytecode/function metadata and dependency initializer order;
- immutable interned strings and numeric/constants tables;
- immutable module export tables and route-registration metadata;
- compiler-produced native frame/response descriptors whose pointed-to bytes
  are embedded in the image;
- application configuration defaults that are independent of the current
  runtime directory.

The first version must reject or omit:

- raw pointers, VM/GC addresses, open closures, or closures containing
  process-local pointers;
- open files, SQLite handles, sockets, threads, mutexes, event-loop state, and
  native backend objects;
- `argv`, environment variables, current time, random values, process ids, and
  package/runtime paths;
- database rows, refresh-token state, credentials, and mutable request state.

## Identity and invalidation

The image header must authenticate:

| Field | Rule |
|---|---|
| Format version | Reject unknown major; allow explicitly compatible minor versions |
| VJ VM/runtime ABI | Exact match required |
| Target | Exact architecture/OS/native dependency identity when native data exists |
| Bytecode image digest | Must match the embedded linked application image |
| Stdlib/runtime digest | Must match the registered runtime capability set |
| Package contract | Package assets remain external and are injected at restore |
| Snapshot schema digest | Reject incompatible field/layout changes |

Invalid images fail closed and the launcher reports that the application must
be rebuilt. The runtime must never silently fall back to compiling source while
claiming a snapshot hit.

## Ownership and GC

Restoration creates a fresh VM-owned graph. Image bytes remain immutable and
may be shared read-only; restored mutable objects are allocated by the current
VM and traced by the current GC. No restored object may retain a pointer into a
previous VM, the image writer, or a compiler-owned arena.

## VJBlog application boundary

VJBlog may snapshot its pure route/configuration metadata, but not its
database connection, schema readiness result, JWT key material loaded from the
environment, refresh-token store, media paths, or listening socket. Its
deserialize-main hook must perform, in order:

1. resolve the current `VJBLOG_PACKAGE_ROOT` and `VJBLOG_ROOT`;
2. validate the provisioned schema without mutation;
3. load process-local authentication and transport policy;
4. create the database/request backends;
5. attach the listener and report `listener.ready`.

Migration and first-admin provisioning remain explicit control-plane commands.

## Required implementation gates

- clean same-target startup loads the image without parsing or semantic
  analysis;
- relocation preserves startup when external package/runtime roots are
  explicitly supplied;
- incompatible runtime, target, bytecode, and schema identities fail closed;
- two processes restore independent mutable state;
- VJBlog real `/health`, JWT, logout, and admin-route tests pass after restore;
- startup trace separates image validation, restore, deserialize-main, and
  listener readiness;
- source `vj run` and formatter remain separate development lanes.

This contract is derived from the V8 custom snapshot limitation that only
heap-safe state can be serialized and from Node's separate deserialize-main and
compile-cache mechanisms. It intentionally keeps VJ's existing `.vjbc`
format backward compatible while defining the next artifact layer.

## Implemented first slice

`vj build <entry.vj> --emit startup-image -o <app.vjimg>` now links the
application with the normal bytecode linker and writes a `.vjimg` container.
`vj-server <app.vjimg>` recognizes the container, validates its fixed
little-endian header, runtime ABI, payload length, header CRC32, and payload
CRC32, then passes only the embedded payload to the canonical bytecode
deserializer. Invalid or incompatible images fail closed; the server does not
compile source as a fallback. This slice is a correct artifact boundary, not
yet a V8-style heap snapshot: it still deserializes bytecode and runs module
initializers, so it must not be reported as the final startup-speed solution.

## Relocatable primitive-state codec checkpoint

The runtime now contains a relocatable state codec for null, bool, inline-int,
double, string, JSON, bounded generic object graphs, typed objects, and
module-owned callable identities. It writes names and value bytes rather than
`VjValue` pointer bits, and restores values through the current VM allocator.
Serialization uses pointer identity only as a process-local lookup key and
stores the resulting stable object ID; this keeps identity lookup bounded
instead of repeatedly scanning the graph. Arrays and objects are registered
before their children are decoded, preserving shared references and allowing
cycles without persisting process addresses. Functions are rebound by
deployment checksum, function index, and verified name; closures restore
closed captures through fresh upvalues. Typed objects are serialized with
module/artifact/type identity and restored with a fresh object allocation; the
receiving VM rebinds metadata and never reuses the producer's shape pointer.
Open upvalues, lazy objects, boxed integers, and native resource handles fail
closed. The preparation and application-run boundaries explicitly re-register
the linked metadata artifact so compiler-owned registry teardown cannot leave
typed object IDs dangling.

This codec is intentionally wired only through the explicit application-global
selector. The current VM global table mixes application bindings with
builtin/function bindings, so serializing the whole table would either capture
process-owned state or require an unsafe skip rule. The selector is the
module/application state-selection contract: unsupported globals fail closed,
and restored heap values are always fresh VM-owned allocations. It carries no
startup-performance credit until source/image equivalence is proven.

The codec exposes an explicit global selector for an application/module-owned
subset. The default all-globals entry point remains strict and fails when any
binding is not relocatable; callers must opt into a selection policy rather
than silently dropping builtin or process-owned bindings. The CLI wildcard
selects all relocatable primitive globals, while heap graphs and callable roots
must be named explicitly. This keeps graph ownership application-defined and
prevents a runtime-specific global name from becoming an implicit exception.

Restore now also requires every serialized name to already exist in the
canonical VM global table. It cannot define a new global during restore; this
keeps module publication and snapshot restoration as separate ownership
boundaries.

The prepared-image container now has a v3 bytecode/state split with independent
length fields, one CRC over the contiguous bytecode-plus-state payload, and a
target identity. Its reader returns the state blob without applying it. The
reader retains v2 compatibility for already-published artifacts, while new
images use v3 so startup authentication reads the mapped payload only once.
The application runner recognizes both versions, restores the state only after
canonical module loading, and fails closed for malformed or cross-target
images. Prepared images skip the ordinary initializer graph and
handoff to `__vj_deserialize_main` after state restoration and before listener
setup; the source/bytecode path still executes initializers normally. The
current state schema is v4 and restores a fresh VM-owned graph; process-local
resources remain outside the image and are recreated by the handoff.

The v3 target identity is currently an exact OS/architecture identity for the
compiled runtime (`macos-aarch64`, `macos-x86_64`, `linux-aarch64`, or
`linux-x86_64`) authenticated in the header. It prevents accidental loading of
native or stateful data produced for another target; it is not a substitute for
the runtime ABI, package, or snapshot-schema identities required by the final
contract.

The build-time preparation API is exposed in `vj/startup_prepare.hpp`, and the
CLI entry is `--emit prepared-startup-image`. It requires non-empty
`VJ_STARTUP_PREPARE_INITIALIZERS` and `VJ_STARTUP_STATE_GLOBALS` comma-separated
allowlists. State names use the VM's canonical global identity (`<canonical
module path>::<name>` for module globals); unqualified source-level names are
not accepted because they are ambiguous across modules. The default
preparation VM exposes the standard-library capability set needed to run
explicitly declared pure preparation hooks; unsupported state fails closed.
Preparation also requires the
`__vj_deserialize_main` handoff to be present. This creates a producer for the
v3 format without treating ordinary application startup as snapshot-safe.

The initializer allowlist also accepts the explicit token `*`. This token means
that the application author has declared every linked module initializer pure
for the isolated preparation VM. It is never implied by omission and it does
not change restore behavior: the runtime still skips the initializer graph and
enters `__vj_deserialize_main` after state restoration. The regular exact-name
allowlist remains the default contract for applications that cannot make the
stronger declaration.

The API itself requires an explicit initializer policy and an explicit state
selector. With the default configuration, any module initializer causes
preparation to be rejected until the application declares its purity. This
makes preparation fail closed until an application has declared a pure
initializer and application-owned state boundary. The API writes a
target-qualified v3 image only after the selected initializers and relocatable
state codec succeed.

Prepared execution also preserves source-level primitive module defaults. Because
the ordinary initializer graph is skipped at restore time, the CLI preparation
boundary always includes every relocatable primitive global in addition to any
explicit application-owned graph roots. An explicit state-root list therefore
narrows heap-graph ownership, but it cannot accidentally turn an initialized
string, number, boolean, or null module global into an uninitialized null.
