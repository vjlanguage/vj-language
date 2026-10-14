# VJ Release Distribution and Runtime Architecture Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

Turn the native release output into a product-grade Linux/macOS distribution.
The release must be self-contained, have a clean runtime source layout, and
publish only tools with a verified support contract.

## Current target scheduling decision (2026-07-21)

The July release cycle intentionally generates and accepts only the current
three-target candidate: Linux x86_64, Linux aarch64, and macOS aarch64.
macOS x86_64 generation is paused until August 2026. `NATIVE-PLATFORM-002`,
`RLS-001`, and `RLS-007` are all deferred until that same review window and
are excluded from the current local release. This is a scheduling deferral,
not removal of platform support: the production four-target manifest, manual
workflow support, and native Intel acceptance requirement remain in place. No
missing macOS x86_64 archive may be replaced by an empty placeholder or a
weakened validation gate.

This plan does not treat a successful compiler build as a release. A task is
complete only after its declared artifact, focused verification, and evidence
are recorded.

## Product Contract

## Long-Term Architecture North Star

VJ releases must evolve from one compiler executable copied out of a build
directory into a versioned language platform. The target architecture is:

```text
bin/
  vj                 stable runtime and project CLI
  vjc                compiler-oriented CLI
  vjbuild            project build CLI
  vjfmt              formatter CLI
  vjdoc              documentation CLI
lib/
  libvj_core         versioned parser, semantic, IR, VM, runtime core
  libvj_llvm_backend optional native-codegen backend
  libLLVM*           target-matched LLVM runtime owned by the bundle
libexec/
  vj-linker/         private target-matched LLD executable and its runtime dependencies
stdlib/
  public VJ modules only
```

The command-line tools must consume the same versioned `libvj_core` contract
instead of each independently linking a duplicate compiler/runtime graph. LLVM
must remain behind `libvj_llvm_backend` as an internal ownership boundary, but
that backend is mandatory in every official VJ distribution. It may load on
demand to keep ordinary execution lean, yet it is always shipped and `vj build`
must work without installing anything else.

This separation is for product evolution, startup isolation, tool consistency,
and ABI governance. It is not a cosmetic attempt to shrink one binary. The
portable distribution may remain substantial because LLVM is substantial; the
meaningful goal is complete native capability without inheriting build-machine
dependencies.

### Product boundary

- **Portable VJ distribution**: `vj`, `vjc`, `vjbuild`, `vjfmt`, `vjdoc`,
  public `stdlib`, `libvj_core`, `libvj_llvm_backend`, target-matched LLVM,
  and the private `libexec/vj-linker` payload. It supports execution and
  native construction immediately after extraction without a bundled Zig
  toolchain.
- **Package ecosystem**: `vjpm` remains a separate future product tier until
  registry, installation, upgrade, and support contracts are GA-ready.

Every official VJ distribution must be self-contained, versioned as one unit,
and installable next to another VJ version without relying on global LLVM or
package-manager state.

## Portable Distribution Contract

For every supported OS and CPU architecture, a portable VJ archive means:

1. A user downloads and extracts the archive without an installer, compiler,
   package manager, Homebrew, apt, LLVM, Zig, or repository checkout.
2. `bin/vj --version` and `bin/vj run <program.vj>` work immediately using
   only operating-system libraries declared as supported system dependencies.
3. The archive supports `bin/vj build` native generation with its bundled,
   target-matched LLVM backend.
4. No executable or shared library records an absolute path to a build host,
   CI tool cache, package-manager prefix, or source checkout.
5. Multiple extracted VJ versions may coexist without global installation or
   environment-variable setup.

### Portable layout and loader policy

```text
vj-<VERSION>-<target>/
  bin/                 executables load libraries relative to themselves
  lib/                 versioned VJ and LLVM backend libraries
  libexec/vj-linker/    private target-matched LLD and linker runtime
  stdlib/              public runtime modules
  docs/
```

- Linux executables and libraries use a relative runtime search path rooted at
  `$ORIGIN/../lib` and target GLIBC 2.35 on both x86_64 and aarch64. LLVM and
  every non-baseline runtime library are part of the archive, never a system
  prerequisite.
- macOS executables and libraries use `@loader_path` / `@rpath`, never a
  Homebrew path. Bundled dylibs must be rewritten to relative install names,
  signed, and verified after archive extraction.
- The native LLVM backend is a bundled mandatory component, not an implicit
  system dependency. Packaging or loading a missing/incompatible backend fails
  the release gate before publication, never at a user's first build command.

### Portable release assembly pipeline

Every official archive is assembled as a dependency-closed release stage, not
uploaded directly from a raw `zig-out/<target>` build directory:

```text
native build
  -> explicit release stage (bin/lib/libexec/stdlib/docs/metadata)
  -> dependency closure (VJ, LLVM, and required non-system libraries)
  -> target relocation (relative loader paths)
  -> target signing
  -> archive
  -> extracted clean-host verification
  -> SHA256SUMS, SBOM, and publication
```

- Linux releases define and test a minimum libc baseline. Build on the oldest
  supported baseline or use an explicitly justified static component strategy;
  never infer broad Linux portability solely from a current CI image.
- Linux releases bundle dependencies that cannot be assumed on the supported
  baseline and verify `$ORIGIN/../lib` resolution after extraction.
- macOS releases rewrite non-system library install names to `@loader_path` or
  `@rpath`, then sign nested libraries/backends before signing each executable.
  No Homebrew, CI tool-cache, source-checkout, or other build-host path may
  remain in `otool -L` output.
- The release stage is immutable. Runtime workflow state, caches, and logs live
  beside the user's project by default (for example `.vj/`) or in an explicitly
  selected state directory, never inside the extracted installation tree.

### Native-build toolchain ownership

Bundling `libLLVM` closes the compiler backend's dynamic-library dependency; it
does not by itself make `vj build` portable. The native-build path must never
discover `zig`, `clang`, `clang++`, `gcc`, `cc`, `ld.lld`, or a source checkout
through the user's `PATH` or working directory.

The released layout therefore needs a private, target-matched LLD payload under
`libexec/vj-linker/`. It is product-owned implementation data, not a second
public CLI: VJ resolves it relative to `bin/vj`, and the generated program must
not require the user to install, configure, or invoke it. Zig is a development
build dependency for VJ itself and must never appear in the release payload. It must
include the target compiler driver, linker support, and compiler runtime. The
mandatory LLVM backend remains in `lib/`.

### macOS native-build boundary

The portable bundle supports `vj run` without Xcode, Homebrew, global Zig, or
global LLVM. Native `vj build` on macOS needs an installed Apple macOS SDK for
system-library linker stubs such as `libz.tbd`. A portable release resolves the
SDK only through `VJ_MACOS_SDK_ROOT`, standard Command Line Tools/Xcode SDK
locations, or `/usr/bin/xcrun`; it never searches `PATH`. If no SDK is present,
the command must fail before linking with `xcode-select --install` guidance.
Apple SDK content must not be redistributed in the VJ archive. Remote native
build is the future zero-local-SDK product path. When an SDK is found, VJ
passes its sysroot and explicit `usr/lib` stub-library path to Zig.

For portable releases, prebuilt target runtime archives in `lib/` are the only
allowed runtime implementation inputs. Recompiling `src/runtime/**`, running
`zig build`, or searching `.zig-cache` is development-checkout behavior and is
an invalid release path. A missing bundle-relative runtime archive or private
toolchain must fail with a direct distribution-integrity diagnostic, never
silently fall back to a host compiler.

### Portable verification gate

For each target, CI must extract the just-built archive into a fresh staging
directory and run with a restricted environment. It must prove:

- `vj --version`
- VJ hello-world execution
- public standard-library import execution
- native build and execution through the bundled LLVM backend
- no forbidden dependency paths in `ldd`/`readelf` on Linux or `otool -L` on
  macOS
- no files outside the extracted bundle are required except approved OS system
  libraries

### Published platforms

- `linux-x86_64`
- `linux-aarch64`
- `macos-x86_64`
- `macos-aarch64`

Windows is not a published target and must not block the native release
workflow.

### Published binaries

The stable release bundle will contain these user-facing tools:

- `vj`
- `vjc`
- `vjbuild`
- `vjfmt`
- `vjdoc`

The release bundle must not contain these surfaces:

- `vjpm`, until its package distribution contract is GA-ready
- test runners, test executables, benchmarks, profiling tools, and debug tools

### Canonical release layout

```text
vj-<VERSION>-<target>/
  bin/
    vj
    vjc
    vjbuild
    vjfmt
    vjdoc
  lib/
    # only versioned runtime/backend libraries required by this target
  libexec/
    vj-linker/     # private target-matched LLD and linker runtime
  stdlib/
    std/
    express/
  docs/
  CHANGELOG.md
  VERSION
  VERSION-NOTES.md
```

`ci-native-<target>` artifacts are internal package-job inputs. They are not
user-facing release downloads. Only `vj-release-<VERSION>` is downloadable as
a formal release artifact.

## Non-Negotiable Release Gates

1. No bundled VJ test fixture, benchmark, debug source, build-cache file, or
   repository-only helper may appear below `stdlib/`.
2. A released binary may not depend on a build-machine path such as Homebrew,
   `/usr/local/opt`, `/opt/homebrew`, a GitHub Actions tool cache, or a local
   source checkout.
3. Every executable in `bin/` must have a supported command contract,
   `--version` identity proof, and a focused smoke test on each native target.
4. `vjpm` remains absent until its public registry, installation, support, and
   upgrade contracts are explicitly promoted to GA.
5. The package job runs only after all four native jobs succeed, validates the
   archive contents, and emits a checksum manifest.

## Execution Plan

### RLS-001: Close the current three-target release graph

- [x] Confirm either the manual `Native LLVM Release` workflow or the documented
  local release driver completes the current Linux x86_64/aarch64 and macOS
  aarch64 candidate graph without a Windows dependency.
- [x] Confirm target transport artifacts are named `ci-native-<target>` and
  that either the package job or the documented `Local package assembly`
  procedure in `docs/guides/native-release.md` emits a three-target candidate
  package and `SHA256SUMS`.
- [ ] Deferred: add macOS x86_64 only after native Intel acceptance evidence is
  available from a physical Intel Mac or the manual `macos-15-intel` runner.
- Evidence: GitHub Actions run URL or local release-driver log, three successful
  current target-native build records, successful candidate package record, and
  final artifact list.
- Current candidate acceptance (2026-07-21): the Linux x86_64 stage was rebuilt
  in the repository-owned Docker Compose `linux/amd64` environment with LLVM
  18.1.8 and bundled LLD. Dependency closure, dependency inventory, closure
  rejection, the `GLIBC_2.35` baseline, and stable-tool smoke all passed. The
  documented candidate package driver then emitted exactly three archives and
  three SPDX SBOMs. The candidate SBOM checker verified every staged file and
  archive checksum, and the extracted archive clean-host smoke passed on the
  native macOS aarch64 host plus matching Linux x86_64 and Linux aarch64
  runtime containers. An independent `shasum -a 256 -c SHA256SUMS` check passed
  for all three archives. This closes the current three-target RLS-001
  candidate acceptance boundary. It does not close the deferred macOS x86_64
  target or four-target production publication.
- Current state (2026-07-19): the local release graph verification confirms
  `release-all` exposes only Linux/macOS x86_64/aarch64 steps; Windows is no
  longer a formal release target. Target-native stage closure and clean-PATH
  `vj build` smoke passed for Linux x86_64, Linux aarch64, and macOS aarch64.
  The documented local package driver produced exactly those three candidate
  archives and a three-entry `SHA256SUMS`; all three checksums were recomputed
  successfully. GitHub Actions verification remains optional while runners are
  unavailable. macOS x86_64 is deferred from the current candidate acceptance
  set. It needs one native Intel acceptance route when resumed: either the
  next physical Intel Mac or the manual `macos-15-intel` runner. Docker, Apple
  Container, Rosetta, and an ARM64 Mac are not substitutes.
  Remote workflow inspection (2026-07-20) found that GitHub `main` still
  serves the earlier manual four-target definition. It has no
  `release_channel` input, no three-target candidate selection, and no current
  staged-package/notarization contract; GitHub rejects the required
  `candidate` dispatch input. The reviewed local workflow must be committed and
  pushed to `main` before Actions can provide current candidate or production
  evidence. Do not dispatch the old workflow as a substitute.
  Publication and dispatch correction (2026-07-20): PR #5 published the
  current manual-only workflow to `main`; PR #6 corrected its matrix expansion
  so candidate targets are derived before build-job expansion. Dispatch run
  `29745768460` was accepted and created the candidate graph, proving the
  current workflow parses and receives `release_channel=candidate`. Its
  `prepare-release-matrix` job was rejected before runner allocation
  (`runner_id=0`, no steps) because the GitHub account reports failed recent
  payments or an exhausted Actions spending limit. No target build, package,
  checksum, or release-artifact claim may be made from that run. Resume the
  same manual candidate dispatch after billing is restored; no workflow code
  change is indicated by this failure.
  macOS aarch64 current-source repair evidence (2026-07-20): Homebrew's `llvm`
  formula supplies `llvm-config` but not the LLD executable payload. The
  macOS workflow now installs the separate `lld` formula and supplies its
  bindir only to release-linker staging. Staging copies the target-native
  `ld64.lld` executable and validates its real `otool -L` non-system inputs;
  `scripts/build/release/stage_artifacts.sh` then stages and rewrites the actual
  dylib closure (`libLLVM.dylib`, `libzstd.1.dylib`, and any other observed
  non-system dependency) under the release bundle. The staging contract does
  not require `liblld*.dylib`, because the Homebrew LLD distribution provides
  LLD as an executable with static LLD libraries. This is target-native stage
  evidence only; it does not replace the blocked GitHub package run or the
  deferred native-Intel acceptance evidence.
  Remote re-dispatch evidence (2026-07-20): after the LLD closure repair was
  merged, candidate run `29746611071` was accepted against the repaired
  `main` revision. Its preparation job again has `runner_id=0` and no steps;
  GitHub's annotation names the same failed-payment/spending-limit condition.
  This rules out a workflow parse or job-graph regression in the repaired
  release definition, but still provides no remote build or package artifact.
  Latest manual candidate dispatch evidence (2026-07-21): run
  `29760991229` was accepted by GitHub but failed before runner allocation;
  its check-run annotation again reports failed recent payments or an
  insufficient Actions spending limit. `runner_id=0`, no preparation steps,
  and skipped build/package jobs provide no native CI artifact evidence.
  Linux aarch64 current-source evidence (2026-07-20): the documented Docker
  Compose release image ran natively as `aarch64` with Zig 0.16.0 and LLVM
  18.1.8. Its complete release stage passed dependency closure, dependency
  inventory, closure rejection, the Linux GLIBC baseline (`<= GLIBC_2.35`),
  and clean-PATH stable-tool smoke. Linux x86_64 has not been re-accepted from
  this current workspace: Docker BuildKit returned `DeadlineExceeded` while
  resolving its `ubuntu:22.04` base image under the default Docker Desktop
  credential store. A temporary public Docker config did resolve and pull the
  amd64 base image, after which the normal Compose BuildKit run reached the
  Dockerfile apt/LLVM layer but returned exit 100. A minimal amd64 Ubuntu APT
  reproduction then made no progress under local QEMU emulation for more than
  150 seconds and was stopped. The current Docker Desktop amd64 execution
  path is therefore not an acceptable release acceptance environment; this is
  not VJ target evidence. Do not substitute the aarch64 stage or historical
  logs for the missing x86_64 stage.

### RLS-002: Establish the standard-library source boundary

- [x] Inventory every top-level `stdlib/*.vj` file and every consumer before
  moving any source.
- [x] Move test and fixture sources such as `funcStruct.vj`, `funcStruct2.vj`,
  `simpleStruct.vj`, `structSizes.vj`, `testHandlerLib.vj`, `testJsonMod.vj`,
  `testMod.vj`, and `testRouter2.vj` into canonical test fixture ownership.
- [x] Relocate any required native-link entry source into a clearly internal
  runtime location after proving all compiler/native-build consumers.
- [x] Leave `stdlib/` with public modules only: `std/` and `express/`, plus no
  root-level test or experiment files.
- Evidence (2026-07-18): moved the eight non-public VJ modules to
  `tests/fixtures/stdlib/`; their six consumer tests now use canonical relative
  fixture imports. Moved the native bundle input to `src/runtime/nativeLinkEntry.vj`
  and updated its C++ detection plus the Zig native-bundle build input. `zig build`
  succeeded and produced `$VJ_ARTIFACT_ROOT/lib/libvj_stdlib_native.o`; all six focused
  module regressions succeeded. The release-package fixture verification produced
  four archives and four checksums containing only `stdlib/std` and
  `stdlib/express`, with no root fixture module.

### RLS-003: Make release staging explicit

- [x] Replace whole-repository standard-library copying with a release staging
  step that consumes only the cleaned public runtime library tree.
- [x] Build all approved stable tools into `zig-out/<target>/bin/`.
- [x] Stage runtime libraries, public standard library files, documentation,
  and release metadata into an isolated target directory.
- [x] Make the package script archive that stage only; it must not infer
  product contents from arbitrary repository directories.
- Progress (2026-07-18): `build.zig` now installs `vj`, `vjc`, `vjbuild`,
  `vjfmt`, and `vjdoc` into `zig-out/<target>/bin/`, and installs
  `libnet_backend.a`, `libvj_native_link.a`, and `libvj_stdlib_native.o` into
  `zig-out/<target>/lib/`. `scripts/build/release/stage_artifacts.sh` materializes a
  strict stage containing only those approved artifacts, public `stdlib/std`,
  public `stdlib/express`, selected user documentation, metadata, and a
  `MANIFEST`; `scripts/build/release/package_artifacts.sh` archives that stage only.
  A real macOS ARM64 stage ran `vj --version` and native `vj build` from an
  isolated temporary app directory. A four-target layout fixture produced four
  stage-only archives and four checksums without fixture leakage.
- Local evidence (2026-07-19): target-native Linux x86_64, Linux aarch64, and
  macOS aarch64 stages all passed dependency closure and clean-PATH stable-tool
  smoke, including packaged `vj build`. The documented local package driver
  produced the three candidate archives plus a matching three-entry
  `SHA256SUMS`, and recomputation of every checksum succeeded. macOS x86_64 is
  deferred until a physical Intel Mac or the manual `macos-15-intel` runner is
  available.
- Content-contract evidence (2026-07-19):
  `scripts/checks/release/check_release_stage_content_contract.sh` now verifies each stage's
  declared stable tools, runtime libraries, public `stdlib/std` and
  `stdlib/express` boundary, documentation, metadata, private LLD, and vendor
  linker sysroot before `scripts/build/release/package_artifacts.sh` creates an
  archive. The three current candidate stages passed this contract before their
  archives and matching `SHA256SUMS` were regenerated and recomputed.

### RLS-004: Promote the stable tool suite

- [x] Define target-native build/install steps for `vjc`, `vjbuild`, `vjfmt`,
  and `vjdoc` alongside `vj`.
- [x] Add target-native `--version` checks and one focused command smoke test
  for each published tool.
- Evidence (2026-07-19): `scripts/checks/release/check_release_stage_tool_smoke.sh` ran on
  the current Linux x86_64, Linux aarch64, and macOS aarch64 candidate stages.
  Each target executed `--version` for `vj`, `vjc`, `vjbuild`, `vjfmt`, and
  `vjdoc` from a clean `PATH`; the focused commands passed were `vj run` and
  native `vj build`, `vjc --check`, `vjbuild version`, `vjfmt` plus
  `vjfmt --check`, and `vjdoc --format json` generation.
- [x] Update public release, README, and installation documentation so the
  supported tool inventory is consistent everywhere.
- Evidence (2026-07-19): README now separates the five-tool portable bundle
  from source-checkout-only `vjpm`; `docs/guides/first-time-setup.md` lists the
  same five bundle paths; `docs/guides/native-llvm-release.md` documents the
  three-target candidate and four-target production scopes plus the full tool
  suite; and `docs/project/RELEASE.md` records the same target/tool contract.
  Focused static verification confirmed all current public entrypoints agree.
- [x] Keep `vjpm` out of the bundle and document its developer-only boundary.
- Evidence (2026-07-19): all three current candidate archives were inspected
  directly and contain no `vjpm` executable. The release-stage content contract
  permits only the five declared stable tools in `bin/`; README, installation,
  and release-owner docs classify `vjpm` as source/developer-only. The retained
  Stage 9 non-release-tool policy is now explicitly marked historical and its
  checker passed with the current portable-release boundary.
- Progress (2026-07-18): a macOS ARM64 release stage passed `--version` for
  `vj`, `vjc`, `vjbuild`, `vjfmt`, and `vjdoc`, then ran `vj run`, `vjc
  --check`, `vjbuild version`, format-plus-check with `vjfmt`, and JSON output
  generation with `vjdoc`. The smoke exposed and directly fixed JSON output
  directory creation in `src/docgen/docgen_output.cpp`. The reusable
  `scripts/checks/release/check_release_stage_tool_smoke.sh` also rejects a staged `vjpm`.
- Local evidence (2026-07-19): the same stable-tool smoke passed from real
  staged Linux x86_64 and Linux aarch64 bundles. macOS x86_64 is deferred;
  the public documentation/inventory items remain open.

### RLS-005: Close LLVM runtime delivery

- [x] Inspect every target release binary with `otool -L` or `ldd` after
  unpacking the formal archive.
- Evidence (2026-07-19): new
  `scripts/checks/release/check_release_archive_dependency_closure.sh` extracts exactly one
  bundle root from a formal archive and runs the existing target-native
  `otool -L`/`ldd` closure contract against it. It passed for the macOS aarch64
  archive locally and the Linux x86_64/aarch64 archives in their matching
  Docker Compose environments.
- [x] Fail the release when a dependency resolves to a build-machine path or
  an unavailable host LLVM installation.
- Evidence (2026-07-19):
  `scripts/checks/release/check_release_dependency_closure_rejection.sh` overrides the active
  target dependency inspector only for `bin/vj`, simulates a Homebrew LLVM path
  on macOS or an `/opt/.../libLLVM.so` host path on Linux, and requires the
  closure gate to fail with its build-machine leak diagnostic. It passed on the
  macOS aarch64 stage and both target-native Linux Docker Compose stages. The
  same rejection check now runs in every GitHub target job after transport-stage
  extraction.
- [x] Choose and document one supported delivery model:
  - Bundle a versioned LLVM shared library and set target-correct runtime
    search paths.
  - Split native code generation into a loadable `libvj_llvm_backend` and
    bundle that backend plus its versioned LLVM dependency.
- [x] Verify a clean host can run the published `vj` and native build path
  without Homebrew, apt LLVM packages, or repository checkout files.
- Evidence (2026-07-19):
  `scripts/checks/release/check_release_archive_clean_host_smoke.sh` extracts a formal archive
  outside the checkout and runs `vj --version`, `vj run`, native `vj build`,
  and the generated executable with `PATH=/nonexistent`. It passed locally for
  macOS aarch64. The new Docker Compose `runtime` service mounts only release
  archives and the verification harness, has no `/workspace` checkout and no
  Zig, LLVM, Clang, or LLD installation, and passed the same archive smoke for
  Linux x86_64 and Linux aarch64. macOS uses its system SDK only for native
  linking; this does not complete deferred macOS x86_64 or production evidence.
- Progress (2026-07-18): chose bundled target-matched LLVM shared libraries.
  Release builds add `@loader_path/../lib` on macOS and `$ORIGIN/../lib` on
  Linux for `vj` and `vjc`. The stage recursively copies every non-system
  macOS dependency of LLVM, rewrites it to `@rpath`, then signs each dylib and
  executable. `scripts/checks/release/check_release_stage_dependency_closure.sh` rejects
  build-machine paths, unresolved `@rpath` entries, missing relative rpaths,
  and invalid macOS signatures. macOS ARM64 verification passed dependency
  closure, stable-tool smoke, and native `vj build` from an isolated app
  directory; its closure contained `libLLVM.dylib` and `libzstd.1.dylib`.
- Local evidence (2026-07-19): Linux x86_64 and Linux aarch64 both passed
  dependency closure and clean-PATH native-codegen smoke from their staged
  bundles. The current three-target candidate now has its checked checksum,
  SPDX SBOM, and release-note evidence. Production still requires a macOS
  Developer ID/notarization identity and native Intel macOS acceptance before
  four-target checksum publication. macOS x86_64 is separately deferred.

### RLS-005A: Build portable dependency-closed release stages

- [x] Replace raw `zig-out/<target>` publication with an explicit release-stage
  manifest covering every approved binary, library, public standard-library
  file, document, and metadata file.
- [x] Resolve, copy, and validate the complete target dependency closure,
  including target-matched LLVM libraries and non-system runtime libraries.
- Evidence (2026-07-19): release staging now writes a deterministic
  `RUNTIME-DEPENDENCIES.txt` from each target's native `otool -L` or `ldd`
  output. The release content contract requires that inventory; archive
  verification extracts the archive, rebuilds the inventory, and rejects any
  difference. Repackaged candidate archives passed this check on macOS aarch64,
  Linux aarch64, and Linux x86_64. Their regenerated `SHA256SUMS` entries also
  passed verification. The stage manifest retains the target-matched LLVM
  runtime and all resolved non-system runtime libraries as release payload.
- [x] Rewrite Linux/macOS loader paths only after the final library layout is
  known; reject absolute build-host and package-manager paths.
- Evidence (2026-07-19): macOS staging now removes non-system absolute
  `LC_RPATH` values from every stable release tool and staged dynamic library.
  Tools that actually load bundled `@rpath` libraries receive the required
  bundle-relative rpath; tools with system-only dependencies are left without
  an unnecessary load command. The closure verifier inspects all staged
  binaries and private linker artifacts, rejecting non-system absolute rpaths.
  The real macOS aarch64 stage and repackaged archive passed; a temporary
  `vj` copy whose rpath was changed to `/tmp/vj` was rejected with
  `absolute build-machine rpath leaked`. The three candidate SHA256 entries
  passed after repackaging.
- [x] Define supported Linux libc baselines per architecture and add a clean
  baseline runtime test for each.
- Evidence (2026-07-19): `scripts/build/tooling/release_linux_glibc_baseline.sh` is the
  shared policy source: `linux-x86_64` and `linux-aarch64` both support
  `GLIBC_2.35`. `scripts/checks/release/check_release_linux_glibc_baseline.sh` checks the
  architecture and highest GLIBC symbol version of all runtime-loaded release
  ELF artifacts. The GitHub native release workflow invokes that gate for both
  Linux targets. Native Docker Compose verification observed `glibc 2.35` in
  both Ubuntu 22.04 target containers; both candidate stages passed the ABI
  gate and both minimal runtime containers passed archive extraction,
  clean-PATH `vj run`, native `vj build`, and generated-program execution.
- [x] Sign every macOS nested library/backend and executable after relocation;
  verify signatures before archiving.
- Evidence (2026-07-19): macOS staging signs after all install-name and rpath
  relocation, covering bundle runtime dylibs, private linker dylibs, every
  stable public tool, and `libexec/vj-linker/bin/ld64.lld`; staging then runs
  strict verification over the same set before it writes the stage manifest.
  The current `macos-aarch64` candidate archive was re-extracted and passed
  the closure/inventory gate, which re-runs strict signature verification on
  every signed artifact. Candidate builds use an ad-hoc signature; production
  retains the separately enforced Developer ID requirement and notarization
  path in the manual workflow. Production notarization now writes the Apple
  JSON result into `NOTARIZATION.json` inside the transported bundle, requires
  the `Accepted` status, and rebuilds `MANIFEST`; the local workflow-contract
  checker proves that evidence cannot be written outside the shipped bundle.
  The production package owner independently rejects a macOS stage with a
  missing/non-Accepted record or a manifest that does not list it, so the
  package job cannot bypass the workflow evidence.
  - Repair evidence (2026-07-19): staging initially failed because
    `install_name_tool` could not enlarge `libvj_core.dylib` load commands
    while replacing build-host paths. `build.zig` now sets Zig's native
    `headerpad_max_install_names` property on both relocatable macOS dynamic
    libraries (`libvj_core` and `libvj_llvm_backend`). A fresh
    `release-macos-aarch64` build followed by formal staging passed the content
    contract, dependency closure, dependency inventory, and stable-tool smoke.
- [x] Add the private target-matched `libexec/vj-linker/` LLD payload and make
  released native builds resolve it only relative to the extracted bundle.
  macOS is the sole exception for platform-native inputs: it resolves the
  installed Apple SDK through `VJ_MACOS_SDK_ROOT`, standard SDK paths, or the
  absolute `/usr/bin/xcrun` path. Verified locally on 2026-07-18 with the
  extracted `macos-aarch64` stage, `PATH=/nonexistent`, `vj build`, and running
  the generated executable.
- [x] Remove all Zig execution and cache-discovery paths from the VJ runtime
  native-build implementation. `src/codegen` now uses direct LLD, direct
  `clang/clang++ --target` only for development cross-runtime compilation, and
  VJ-owned installed artifacts only; it never invokes Zig or scans
  `.zig-cache`. Verified by source execution-point scan and the extracted
  `macos-aarch64` clean-PATH smoke on 2026-07-18.
- [x] Verify the Linux target-matched LLD/sysroot contract on both native
  release runners. The implementation stages CRT startup/end objects, static
  C++/compiler runtimes, and link-time `c/m/dl/z` inputs under
  `libexec/vj-linker/sysroot`; completion requires extracted clean-PATH
  `vj build` and generated-program execution on `linux-x86_64` and
  `linux-aarch64`. Verified locally on 2026-07-19 through the repository-owned
  Linux Compose environment for both target-native architectures.
- [x] Remove every portable-release fallback to `PATH` tools, `.zig-cache`,
  `zig build`, or checkout `src/runtime/**`; retain development-only resolution
  only when execution is demonstrably from a source checkout.
- Evidence (2026-07-19): the native LLD resolver recognizes a formal bundle
  only through its adjacent `VERSION` metadata and then accepts only the
  bundle-relative private LLD/sysroot; missing bundled LLD fails rather than
  continuing to PATH or package-manager discovery. The stable-tool and clean
  archive smokes now run with `PATH=/nonexistent`,
  `VJ_USE_SYSTEM_LINKER=1`, `VJ_ZIG=/nonexistent/zig`, and a nonexistent Zig
  cache. macOS aarch64, Linux x86_64, and Linux aarch64 each completed native
  builds under those settings; both Linux archives additionally ran in the
  minimal no-checkout runtime container. Development linker discovery remains
  available only when the executable is not recognized as a formal bundle.
- Progress (2026-07-19): `scripts/build/release/stage_manifest.sh` is the checked-in
  source of truth for published targets, stable tools, static runtime assets,
  public stdlib modules, user documentation, and metadata. Both staging and
  packaging scripts source it; stage output emits a concrete `MANIFEST`.
  The release-only native-build resolver uses bundle-relative LLD and staged
  runtime/link inputs; it rejects Zig toolchains and does not scan `.zig-cache`.
  macOS ARM64, Linux x86_64, and Linux aarch64 manifest-driven stages passed
  dependency closure and the clean-PATH stable-tool gate, including packaged
  `vj build` and generated-program execution. The same extracted-stage smoke
  now covers packaged Workflow VM execution (`vj run --workflow`) and native
  Workflow compilation/execution (`vj build --workflow`) with a `TASK` plus
  explicit `IF` source graph; current-source evidence passed on 2026-07-19 for
  macOS aarch64 and both Docker-native Linux candidate targets. macOS x86_64 is deferred pending
  one native Intel acceptance route: a physical Intel Mac or `macos-15-intel`.
- Evidence: checked-in stage manifest, dependency scan report, loader-path
  report, macOS signature report, and extracted clean-host test results.

### RLS-006: Modularize only after delivery is closed

- [x] Establish a versioned internal `libvj_core` boundary for parser,
  semantic analysis, IR, VM, and runtime code shared by stable tools.
  - Progress (2026-07-19): `libvj_core` now owns the shared release graph and
    is packaged as `libvj_core.dylib` / `libvj_core.so`; `vj`, `vjc`,
    `vjbuild`, `vjfmt`, and `vjdoc` are thin consumers. The internal public
    header exposes ABI version and compatibility queries. The three-target
    candidate (`macos-aarch64`, `linux-x86_64`, `linux-aarch64`) produced real
    archives and passed extracted-archive dependency closure, dependency
    inventory, and clean-PATH `vj run` plus native `vj build` smoke tests.
    This closes only the shared-core boundary. LLVM remains directly linked by
    the core until the next LLVM-backend isolation item is implemented.
- [x] Keep `vj` as the stable CLI entrypoint; do not change its command
  contract while extracting the shared core.
  - Progress (2026-07-19): `build.zig` retains `src/main.cpp` as the sole
    release CLI driver and links that thin executable to `libvj_core`. New
    `make check-release-vj-cli-contract` fixes the structural owner and the
    extracted-archive command contract together. The candidate
    `macos-aarch64`, `linux-x86_64`, and `linux-aarch64` archives each passed
    clean-PATH `vj --version`, `vj --help`, rejected unknown-command, `vj run`,
    native `vj build`, and generated-program execution checks.
- [x] Isolate LLVM-specific native codegen behind `libvj_llvm_backend` so
  ordinary `vj run` does not load LLVM unless native generation is requested.
  - Evidence (2026-07-19): the core facade loads the versioned backend only on
    native-codegen entry, while the backend owns the LLVM link. Fresh
    `linux-x86_64` and `linux-aarch64` clean-runtime archive tests used
    `LD_DEBUG=libs`: `vj run` loaded only bundled `libvj_core.so`, while
    `vj build` then loaded bundled `libvj_llvm_backend.so` and `libLLVM`.
    The fresh macOS aarch64 stage likewise showed bundle-local core only for
    `vj run`; its formal native-build smoke passed with a deliberately invalid
    checkout-shaped `src/vendor/libsodium.a`, proving the bundle linker uses
    only its staged private sysroot inputs.
- [x] Introduce ABI/version checks, target-correct rpaths, and fallback-free
  diagnostics for a missing or incompatible backend.
  - Evidence (2026-07-19): the loader resolves only the bundle-relative
    backend path, validates the required `vj_llvm_backend_get_api` symbol and
    ABI version before retaining the dynamic-library handle, and emits an
    explicit error for a missing backend, missing API symbol, or ABI mismatch.
    `check_release_macos_llvm_backend_diagnostics.sh` replaced a staged backend
    with each of those real failure modes: `vj build` rejected all three, and
    `vjc --emit-asm` rejected the missing-backend case. The ABI-mismatch probe
    reports `expected 1, got 2` without dereferencing data after `dlclose`.
    A fresh macOS aarch64 stage passed the backend static contract,
    dependency-closure gate, stable-tool smoke, and this diagnostic probe.
    Fresh Docker Compose `linux-x86_64` and `linux-aarch64` stages also passed
    dependency closure and clean-PATH native-build smoke with the backend
    `RUNPATH` rewritten to `$ORIGIN`; their private linker sysroots contain all
    required C++, GCC, glibc, and target-vendor link inputs.

### RLS-007: Publish size and portability evidence

- [x] Record compressed archive size, unpacked size, individual executable
  sizes, and bundled runtime-library sizes for the three current targets.
  - Evidence (2026-07-19):
    [three-target candidate size evidence](vj-release-size-evidence-2026-07-19.md)
    records final archive and unpacked sizes, all five shipped tools, every
    significant bundled runtime library, and the matching SHA256SUMS values.
- [x] Record `vj --version`, `vj run`, `vjc --version`, `vjbuild --version`,
  `vjfmt --version`, and `vjdoc --version` results from unpacked bundles.
  - Evidence (2026-07-19): all three current candidate archives passed the
    expanded clean-host archive gate. The five tools reported
    `v0.2.0-beta.3`; macOS ran on the native host and each Linux target ran in
    its matching Docker Compose runtime container with no Zig, global LLVM, or
    repository checkout.
- [x] Publish `SHA256SUMS` with the current three-target candidate archives.
  - Evidence (2026-07-19): the candidate package owner script emitted matching
    hashes recorded in
    [three-target candidate size evidence](vj-release-size-evidence-2026-07-19.md).
- [ ] Publish `SHA256SUMS` with the four formal production archives after
  `macos-x86_64` native Intel acceptance resumes.
- [x] Publish an SPDX 2.3 SBOM that records VJ, LLVM, bundled native
  libraries, versions, licenses, and source provenance for each current
  candidate archive.
  - Evidence (2026-07-19): `package_release_artifacts.sh` now automatically
    writes one `sbom/*.spdx.json` sidecar per archive. The final three-target
    candidate validation proved each SBOM's archive SHA256, complete staged-file
    coverage, VJ `Apache-2.0`, LLVM `Apache-2.0 WITH LLVM-exception`, and
    component provenance. The evidence record contains the final hashes and
    coverage counts.
- [x] Update release notes with platform support, tool inventory, LLVM
  delivery model, and known exclusions.
  - Evidence (2026-07-19): the bundle-owned `VERSION-NOTES.md` now names the
    three candidate targets, all five tools, lazy bundled LLVM/LLD delivery,
    the macOS SDK boundary, Windows exclusion, deferred macOS x86_64, and the
    production-promotion boundary. A fresh final package archive was inspected
    for all three targets and each contained the updated note sections.

## Ordering Rule

Execute tasks strictly in this order: `RLS-001` through `RLS-007`.

Do not start shared-library extraction to solve a packaging defect. First make
the existing product layout clean and self-contained; then use measured
duplication, startup cost, and ABI requirements to justify modularization.

## Follow-on binary modularization

`RLS-006` closes the release-critical shared-core and LLVM lazy-loading
boundary. It does not by itself authorize arbitrary fine-grained shared-library
splitting. The follow-on product architecture, measurement gates, component
boundaries, and extraction order are owned by
[VJ Release Binary Modularization Plan](vj-release-binary-modularization-plan-2026-07-20.md).
That plan is intentionally `planned`: it does not change the completed
`RLS-006` evidence or claim an archive-size reduction before new per-target
measurements exist.

## Completion Definition

The current candidate scope is complete only when its three target builds, the
final candidate package, clean-host dependency checks, tool smoke tests,
content-manifest checks, checksum generation, and public documentation review
all succeed. The wider Linux/macOS release plan remains open until deferred
macOS x86_64 native Intel evidence is added and that target joins the formal
package.

## Related product plan

Workflow control blocks, Workflow IR, workflow runtime, persistence, executors, connectors, and the future Canvas are owned by VJ Workflow Platform Architecture Plan (unavailable retained target: `vj-workflow-platform-architecture-plan-2026-07-18.md`).

Manual candidate and production workflow operation is documented in
[Native LLVM Release Guide](../guides/native-release.md). This guide describes
the process only; it is not evidence that a release has passed its gates.
