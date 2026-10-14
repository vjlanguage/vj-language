# VJ Runtime Execution Modes Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: Accepted for the current CLI surface

This document freezes the meaning of the five Runtime Superset product modes.
The mode names are semantic roles; they are not a promise that every role is a
top-level `vj` subcommand. The current CLI must reject an unimplemented mode
name instead of silently selecting another path.

| Mode | Current invocation | Reads VJ source at process startup | Compiles at process startup | Invokes a separate VJ compiler process at startup | Writes mutable cache | Runtime result |
|---|---|---:|---:|---:|---:|---|
| `run` | `vj run <entry.vj>` | Yes on a cold/invalid cache; no source-main on a valid artifact path | Yes on a cold/invalid cache, in the `vj` process | No; `vj` is both driver and compiler for this invocation | Yes unless the caller selects a read-only artifact or disables cache | Development VM execution; source/cache selection is visible and measurable |
| `prepare` | `vj build <entry.vj> --emit prepared-startup-image -o <app.vjimg>` | During the build command, never when the image is later started | Yes during preparation, in the `vj` process | No; native linker/toolchain subprocesses are not VJ compiler processes | Build cache may be used; the image output is an immutable user artifact | Produces a target-qualified prepared image; preparation never starts a listener |
| `start` | Direct native executable, or `vj-server <app.vjimg>` for a bytecode/image artifact | No VJ source | No compiler process | No | No development cache writes | Production artifact startup; invalid artifacts fail closed |
| `build` | `vj build <entry.vj> --emit bytecode|exe` | During the build command | Yes during the build command, in the `vj` process | No; native linker/toolchain subprocesses do not change this boundary | Yes by default, `--no-cache` disables mutable build-cache reuse | Produces a portable bytecode bundle or target-specific native executable |
| `native` | `vj build <entry.vj> --emit exe` | During the build command, not when the executable starts | Yes during the build command, in the `vj` process | No | Yes by default, `--no-cache` disables mutable build-cache reuse | Target-specific native AOT artifact; execution is the artifact's own process |

`vj prepare`, `vj start`, and `vj native` are not current top-level commands.
They are rejected with a non-zero exit status and an `Unknown command` error.
The canonical spellings above are therefore part of the contract; adding a
future alias requires a separate CLI contract change and must not be done by
falling back to `run` or `build`.

The only explicit VJ compiler process is `vj compiler-service <entry.vj>`. It
is a development service process that owns a persistent parser/module graph
and publishes cache artifacts for a separate application process. It may read
source and compile when it starts or refreshes; an application started from a
valid artifact must never launch it implicitly. A native linker, system linker,
or other target toolchain child is an implementation subprocess, not a second
VJ compiler process and does not alter the application startup contract.

`vj run <entry.vj>` and `vj build <entry.vj>` perform compilation in the
invoking `vj` process when compilation is required; they do not implicitly
spawn `vj compiler-service`. `vj compiler-service` is the explicit opt-in
exception and its process lifetime is owned by the caller. `vj-server`, a
direct native executable, and artifact `vj run` never invoke a VJ compiler
process at startup.

The current `run` mode has two distinct inputs: a VJ source entry invokes the
development compiler/cache path, while a `.vjbc` or `.vjimg` input loads the
validated artifact path. A valid artifact is not permitted to re-enter source
parsing or semantic compilation. The `.vjimg` path is a prepared-image
container with an explicit restore/deserialize-main boundary; it is not a
claim that the VM heap is a portable process snapshot.

The source-read boundary is observable, not inferred from the file suffix. A
source entry may be read during `vj run` or during `vj build`/`prepare`; a
valid `.vjbc`/`.vjimg` passed to `vj run`, a direct native executable, or
`vj-server` must run without the source file being present. Those artifact
startup paths may read the artifact and explicitly provisioned runtime/package
inputs, but they may not reopen the source entry or invoke the compiler.

Mutable-cache ownership is also explicit. A source `run` may create the run
cache when `VJ_RUN_CACHE` is enabled; `vj build` and native preparation may
create the build cache unless `--no-cache` is supplied; and the explicit
`compiler-service` may publish its run/module cache. Artifact `run`, direct
native startup, and `vj-server` are read-only with respect to development
caches, even when `VJ_RUN_CACHE_DIR` or `VJ_CACHE` points at an empty writable
directory. Artifact output files are user-selected build outputs, not mutable
cache state.

The CLI fixture covers the complete current mode surface:

| Fixture case | Real command path | Expected result |
|---|---|---|
| source run | `vj run entry.vj` | VM output and source compiler trace |
| prepare | `vj build entry.vj --emit startup-image -o app.vjimg` | image is produced and starts through `vj-server` |
| start | direct native executable and `vj-server app.vjbc`/`app.vjimg` | artifact output without source/compiler phases |
| build | `vj build entry.vj --emit bytecode|exe` | bytecode or native artifact is produced |
| native | the `--emit exe` AOT build lane | target-native output starts without source |
| invalid mode | `vj prepare`, `vj start`, `vj native` | non-zero `Unknown command`, with no alias fallback |
| invalid combination | incomplete prepared-image selection | non-zero actionable diagnostic |

The fixture is executable at
`scripts/checks/runtime/check_vj_runtime_execution_modes.py`; it uses a
single source fixture and checks both VM and native output rather than
accepting command exit status alone.

Trace ownership is mode-specific and phase names are not synthesized:
source `run` records source parse, semantic analysis, IR/bytecode generation,
VM creation/load, and execution; bytecode/image startup records artifact load,
VM creation/module load/initialization, and main; native AOT records native
process/runtime initialization and process completion. Listener readiness is
recorded only by a real listener fixture. `vj-server` closes its trace lifecycle
with `startup.end` on both successful and failed artifact runs.

Invalidation is fail-closed at the owning boundary:

- source/cache identity mismatch causes source compilation or cache rebuild;
- bytecode/image schema, runtime ABI, target, checksum, or capability mismatch
  rejects the artifact;
- a native artifact with an incompatible target or staged dependency identity
  is not started as another mode;
- an invalid production artifact does not silently compile source.

These rules are enforced at the owning boundary rather than by a fallback:
the run-cache manifest rejects cache/compiler/source/dependency identity
mismatches and recompiles from source; the bytecode loader rejects schema,
size, and checksum mismatches; the startup-image loader rejects runtime ABI,
target, size, and checksum mismatches; and the native build fingerprint
changes when its source/compiler/native inputs change. Release startup must
also reject a native executable whose target or staged dependency identity is
not exact; that is a release-layout gate, not a reason to reinterpret the
artifact as source `run`.

The focused proof is `python3 scripts/checks/runtime/check_vj_runtime_execution_modes.py`. It runs a source
fixture through the VM `run` path, explicitly starts `vj compiler-service` as
the only separate VJ compiler process, and builds bytecode and a native
artifact, then
deletes the source before running the bytecode through both `vj run` and
`vj-server` plus the native executable. It checks the source trace for
`source.parse` and rejects compiler phases in every artifact-start trace. The
same proof checks that the three unimplemented mode spellings fail closed and
that the invalid prepared-image invocation is rejected. It also observes
positive writes from cached source `run` and native `build`, plus the absence
of writes from `--no-cache` build, artifact `run`, direct native startup, and
`vj-server`. Startup phase claims remain owned by the separate
`VJ_STARTUP_TRACE_FILE` trace contract and its real listener gates.
