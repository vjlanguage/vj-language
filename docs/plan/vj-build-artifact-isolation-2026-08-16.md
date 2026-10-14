# VJ Build Artifact Isolation Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Decision

`zig-out/` is only the repository-level artifact namespace. It is not a
build prefix and must never be used as a shared `bin/` or `lib/` directory.

The default Zig install prefix is now partitioned by the target triple and
build identity:

```text
zig-out/
└── targets/
    └── <target-triple>/
        └── <optimize>-<llvm|no-llvm>-<static|dynamic>-<sanitizer>-<os>-<profile>-<options-hash>/
            ├── bin/
            ├── lib/
            └── stdlib/
            └── deps/
                └── <dependency>/
```

This prevents a Linux ELF, macOS Mach-O, static core, dynamic core,
LLVM-disabled tool, worker-only graph, or optionally compiled product from
replacing a different build product through an incremental install or a shared
workspace volume.

## Invariants

1. Every default install is target/configuration/profile-owned.
2. An explicit `--prefix` is only a namespace root; the build still appends
   `targets/<target-triple>/<variant>`. It is never an escape hatch.
3. The variant includes a stable hash of every code-producing build option.
   Adding a new code-producing option requires adding it to this identity
   input before the option can be used by a release or CI job.
4. Cross-target jobs must use separate Zig cache directories as well as
   separate install prefixes.
5. Test scripts must receive the selected prefix explicitly; they must not
   assume any default artifact directory contains the current product.
6. Release staging remains a deliberate copy from one isolated prefix into a
   named release bundle; it must not build into a shared directory.

## Migration batches

- **B01 — default prefix isolation:** make `build.zig` select the canonical
  target/configuration/profile prefix, including the option fingerprint. This
  is the architectural guard and now also covers `l5-worker-only`.
- **B02 — path ownership:** remove direct `zig-out/...` paths from build graph
  actions and resolve them from `b.install_path`.
- **B03 — verification scripts:** make native, VM, LSP, formatter, and release
  scripts accept a binary/prefix bundle instead of discovering shared paths.
  The active WF010 native verifier now consumes `VJ_ARTIFACT_ROOT` and selects
  the platform-owned core library from that namespace. Historical standalone
  workflow scripts still reference shared paths and remain explicitly open;
  they are not release evidence and must be migrated before B03 closes.
- **B04 — CI/container isolation:** derive `ZIG_LOCAL_CACHE_DIR`,
  `ZIG_GLOBAL_CACHE_DIR`, and `--prefix` from the target/configuration key;
  never mount one producer's `zig-out` into another producer.
- **B05 — release proof:** add a collision test that builds two incompatible
  target/configuration profiles and proves their artifact identities and file
  types remain distinct.

## Current scope

B01 is the first implementation slice. B02 is now enforced for the build
graph's generated native outputs. B03–B05 remain open until the direct path
consumers and CI/container entry points have been migrated. A build is not
considered isolated merely because its compiler cache is isolated.
