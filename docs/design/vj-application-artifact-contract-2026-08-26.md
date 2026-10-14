# VJ Application Artifact Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: Accepted for the current release line

This document defines the application artifacts that VJ may publish and run
without compiling the source entrypoint at process startup. It is deliberately
separate from the development run cache: a cache is an implementation detail,
while an application artifact is a user-facing deliverable.

## Supported artifact modes

### Portable bytecode bundle

The `.vjbc` format is a linked VM application bundle. The entry module and its
compiled import graph are serialized into one file; `vj run app.vjbc` loads it
directly and does not resolve or compile the source graph.

The bundle is portable across hosts that provide the same compatible VJ VM and
bytecode contract. It is not a native executable and must not be treated as a
cross-version universal binary. The loader rejects a bundle whose bytecode
major, minor, or patch version differs from the runtime serializer contract.
The serialized checksum is verified before the module is returned to the VM.
Linked application bundles also carry the ordered dependency-module
initializer names required before the entry function runs; direct artifact
execution therefore has the same module initialization semantics as the
source/cache runner. Application package assets remain external and are
located through the package/runtime-root configuration, not through embedded
absolute source paths. The standalone `vj-server` host accepts an explicit
`--package-root <path>` argument for this configuration; applications must
not depend on the artifact's source-file location or the launcher's current
working directory.

### Native executable

The native mode produces a target-specific executable. Its identity includes
the target triple, VJ/native ABI, compiler/runtime implementation, optimization
configuration, and every linked native dependency. A native artifact may be
started without parsing its VJ source, but its native dynamic libraries and
package-owned runtime assets must be staged according to the release bundle
layout for that target.

Native artifacts are not portable across target triples or incompatible native
dependency sets. A clean package startup gate must validate the staged layout
and execute a real listener before the artifact is considered publishable.

The reusable native stdlib/Express bundle is accompanied by
`lib/libvj_stdlib_native.o.manifest`. The manifest binds the bundle hash,
`src/runtime/nativeLinkEntry.vj` hash, VJ version, target identity, and
`libvj_native_link.a` hash; it is package evidence and does not represent a
serialized VM snapshot.

## Snapshot and embedded-state boundary

The current release does not support serialized VM startup snapshots, V8-style
code caches, or arbitrary embedded application state. No release command may
imply that a `.vjbc` file contains a reusable VM heap or initialized server.
Startup state remains owned by the runtime and application data directories.

Static client assets, migrations, templates, and media are package/runtime-root
inputs for VJBlog rather than hidden VM state. They must remain visible in the
staged package contract so operators can inspect, replace, back up, and restore
them independently.

Future snapshot work requires a separate artifact version and explicit rules
for target, VM ABI, native dependency, runtime configuration, and state
invalidation. It cannot be introduced by reinterpreting the existing `.vjbc`
format.

## Invalidation rules

| Input | Bytecode bundle | Native executable | Development run cache |
|---|---|---|---|
| Source content/API | Rebuild required | Rebuild required | Rebuild or relink as appropriate |
| Bytecode/VM ABI or serialized artifact schema | Reject at load | Reject from release contract | Invalidate manifest |
| Target triple | Not encoded as native code | Exact match required | Target-specific identity |
| Compiler/runtime bytes | Not required for loading a valid bundle | Included in build identity | Content fingerprint, not timestamp |
| Native dependency bytes | Not required unless loaded by app FFI | Exact staged identity required | Included when native compilation uses it |
| Runtime configuration/data | Supplied outside the artifact | Supplied outside the artifact | Never silently baked into identity |

## Local artifact namespace selection

Each target/configuration build is installed into an immutable content-addressed
namespace under `zig-out/targets`. Older namespaces may remain while a running
compiler service or application still uses them. Local resolvers therefore
filter by the requested configuration and select the unique newest executable
when no explicit `VJ_ARTIFACT_ROOT` is supplied; release and CI callers should
provide the exact root. Resolvers must never delete or replace a namespace
that may still be mapped by a live process.

## Required evidence

- `scripts/checks/stages/check_stage12_2_bytecode_artifact.py` proves clean
  bytecode startup and incompatible-version rejection.
- `scripts/checks/product/vjblog/check_vjblog_fast_launcher.py` proves warm
  local API and React startup without invoking Zig.
- `scripts/checks/product/vjblog/check_vjblog_native_bundle_manifest.py` proves
  the staged native stdlib/Express bundle identity and sidecar manifest.
- Native and npm release gates remain responsible for target-matched libraries,
  clean-install package layout, and real listener startup.
