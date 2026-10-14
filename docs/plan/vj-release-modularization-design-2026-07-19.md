# RLS-006 Modular Core Design

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Status

Design and implementation record for `RLS-006`. The owning task status remains in
`docs/plan/vj-release-distribution-architecture-plan-2026-07-18.md`.

The shared-core child is complete as of 2026-07-19: `libvj_core` owns the
release compiler/runtime graph, all five stable tools consume it, and the
three-target candidate archives passed extracted-archive closure and clean-host
native-build evidence. This does not complete `RLS-006`: LLVM currently remains
a direct dependency of `libvj_core`, so the required `libvj_llvm_backend` split,
lazy loading, backend diagnostics, and size/cold-start comparison remain open.

## Pre-Change Candidate Baseline

The 2026-07-19 three-target candidate has a duplicated stable-tool graph.

| Target | `bin/` total | `vj` | LLVM runtime | Private LLD |
| --- | ---: | ---: | ---: | ---: |
| linux-x86_64 | 96,896 KiB | 62,549,104 B | 123,362,536 B | 5,134,272 B |
| linux-aarch64 | 96,896 KiB | 62,383,656 B | 116,173,792 B | 4,859,776 B |
| macos-aarch64 | 11,324 KiB | 7,248,800 B | 126,559,728 B | 5,908,448 B |

`build.zig` currently adds parser, semantic, IR, VM, runtime, and most
code-generation sources directly to release executables on non-Windows
targets. The existing `vj_core_*` static archives are Windows-only build
partitions, not a versioned shared runtime contract. They do not remove the
Linux/macOS stable-tool duplication.

## Required Runtime Layout

```text
bin/vj, bin/vjc, bin/vjbuild, bin/vjfmt, bin/vjdoc
  -> lib/libvj_core.<abi>
       parser, semantic, IR, bytecode, VM, runtime, module loading,
       standard native facilities, stable tool-facing C ABI
  -> lib/libvj_llvm_backend.<abi>
       LLVM integration, native code generation, LLD invocation
       loaded only for native-generation requests
  -> lib/libLLVM.<target-version>
       mandatory bundled dependency of libvj_llvm_backend

libexec/vj-linker/
  -> target-matched LLD and link sysroot
```

`libvj_core` must not link LLVM. `libvj_llvm_backend` is mandatory release
payload but is not loaded by `vj run`, `vjfmt`, or non-native CLI operations.
The CLI programs remain thin entrypoints and preserve their existing commands.

## ABI Boundary

1. Add one internal, versioned C ABI header under `include/vj/` for the core
   loader and backend loader. It must expose an ABI version query and explicit
   compatibility check.
2. Tools may use that ABI; they must not link a private copy of core source.
3. `libvj_core` loads the backend by bundle-relative path only in a formal
   release. A missing or incompatible backend is an explicit native-build
   error, never a system LLVM or PATH fallback.
4. The backend ABI is independent from the public embedding ABI already owned
   by `include/vj/`.

## Migration Order

1. Introduce `libvj_core` with real parser, semantic, IR, VM, runtime, module,
   and bytecode ownership; migrate `vj` to link it.
2. Migrate `vjc`, `vjbuild`, `vjfmt`, and `vjdoc` to the same core rather than
   duplicating source sets.
3. Extract all LLVM-dependent source from the core into
   `libvj_llvm_backend`; introduce explicit lazy backend loading.
4. Apply target-correct loader paths, ABI compatibility diagnostics, release
   staging, archive closure, and clean-host tests to both libraries.
5. Compare tool sizes and cold-start measurements against the baseline above.

## Non-Negotiable Constraints

- Do not replace the core with a wrapper library that leaves source ownership
  duplicated in the tools.
- Do not statically link LLVM into `libvj_core` or any stable CLI.
- Do not make LLVM optional in official packages.
- Do not use PATH, Homebrew, APT, Zig, a checkout, or a global LLVM as a
  release-time backend fallback.
- Do not mark `RLS-006` complete until all five stable tools consume the shared
  core, native generation has the separate backend boundary, and before/after
  size and cold-start evidence exists.
