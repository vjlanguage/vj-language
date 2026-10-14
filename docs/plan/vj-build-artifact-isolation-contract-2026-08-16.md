# VJ Build Artifact Isolation Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

Every generated product must be owned by one complete build identity. A target,
optimization mode, linkage mode, sanitizer profile, operating system, product
profile, or code-producing option must never read or publish an artifact from a
different identity.

## Canonical namespace

The Zig build graph derives one install prefix before registering product
steps:

```text
zig-out/targets/<target-triple>/<optimize>-<codegen>-<linkage>-<sanitizer>-<os>-<profile>-<options-hash>/
```

All install artifacts and build-owned dependency outputs are descendants of
that prefix. Dependency outputs use:

```text
<isolated-prefix>/deps/<dependency>/
```

Release-only vendor archives use:

```text
<isolated-prefix>/vendor/<release-target>/
```

The namespace is selected in `build.zig` before the normal graph or the
`l5-worker-only` early-return graph is registered.

## Fail-closed rules

1. A build must reject `DESTDIR` installs because a system destination is not a
   product namespace.
2. Release vendor, linker, artifact staging, and generated-native verification
   scripts must receive `VJ_ARTIFACT_ROOT`. They fail when it is absent or does
   not contain the complete `targets/<triple>/<variant>` namespace; they must
   not invent `.zig-cache`, `zig-out`, or source-tree output paths.
3. Release build code must resolve vendor archives below the current isolated
   prefix. A target-matched archive from another prefix is invalid even when
   its target name matches.
4. A consumer must link the artifact produced by its own namespace. Path
   strings such as `$VJ_ARTIFACT_ROOT/bin/vj` are development conveniences only and
   are not release evidence.
5. The build graph has no source-tree, system-library, legacy `zig-out`, or
   cross-prefix fallback for a generated archive. A target without a
   `targetName` mapping fails while the graph is being constructed.
6. Absolute paths derived from the isolated prefix must enter Zig as
   `cwd_relative` paths; they must not be passed through `b.path`, which is
   reserved for paths relative to the build root.

## Required gates

The focused artifact gate must prove at least:

- static and dynamic builds of the same host target produce different roots;
- `l5-worker-only` produces a profile-owned root;
- the workflow verification install completes from one selected root;
- release vendor/linker scripts fail without `VJ_ARTIFACT_ROOT`;
- no release staging path resolves through `.zig-cache/vj-release-targets` or
  `zig-out/<target>`.
- build graph consumers reject the old source-tree RE2/libsodium archives and
  resolve them only below the current isolated prefix.
- a malformed `VJ_ARTIFACT_ROOT` is rejected even when it is non-empty;
- graph construction rejects a non-canonical install prefix before any product
  step can write an artifact.

## Current evidence

On 2026-08-16 macOS arm64:

- static workflow verification passed with root ending in
  `Debug-no-llvm-static-none-macos-compiler-c3e233b773ceb06c`;
- dynamic workflow verification passed with root ending in
  `Debug-no-llvm-dynamic-none-macos-compiler-6e0368635dcdd502`;
- `l5-worker-only` passed with the separate `l5-worker` profile root;
- the default RE2-enabled development profile is intentionally not claimed as
  closed until its target-matched vendor archive is generated inside the same
  namespace. The earlier source-tree fallback is residual debt and must not be
  used as release evidence.

The build graph fallback itself is now removed. The remaining legacy paths in
standalone `scripts/workflow/tests/**/*_native.sh` are deliberately outside the
active build graph and remain a migration queue; they are not accepted as
product or release evidence. Their old shared paths must not be reintroduced
into any build step. The queue is closed only when each script consumes the
canonical `VJ_ARTIFACT_ROOT` contract.

On 2026-08-16 Linux arm64 container verification:

- The lowering, structured-runtime, durable-runtime, and event-durable WF010
  gates passed `21/21` in the isolated Linux arm64 container.
- The generated native contextual-controls gate passed `44/44` for the
  dynamic namespace and `49/49` for the static namespace.
- The dynamic native verifier now selects the Linux-owned `libvj_core.so`
  from the selected namespace; it no longer assumes the macOS `.dylib` name.
- The Linux verification image declares `libsqlite3-dev` as a build-time
  dependency, so native verification does not borrow a host library path.
- This is Linux arm64 container evidence, not hosted Linux-machine evidence.
  It proves namespace and clean-profile behavior in the reproducible
  container lane; a hosted-machine gate remains a separate acceptance claim.
