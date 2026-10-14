# VJ Release Binary Modularization Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Complete for the current three-target candidate (2026-07-20); not
production acceptance.  
**Owner:** Portable VJ Language Platform.  
**Parent release evidence:** [VJ Release Distribution Architecture Plan](vj-release-distribution-architecture-plan-2026-07-18.md), especially completed `RLS-006` and `RLS-007`.

## 1. Decision

VJ will keep one authoritative execution core and move only independently
requested subsystems behind versioned, package-relative load boundaries.

The product is not being split merely to make `bin/vj` look small. A formal
release must still carry a target-matched LLVM/LLD toolchain so that `vj build`
works on a clean machine. The relevant product outcomes are:

- `vj run` starts without loading LLVM, native linker code, workflow services,
  network services, or debug/profiling facilities.
- `vj build` loads the bundled LLVM/LLD components only when native output is
  requested.
- The package remains download, extract, and run ready, with no Zig,
  Homebrew, APT, global LLVM, or checkout dependency.
- Each shipped component has one owner, one ABI contract, and one
  bundle-relative loader path.
- Archive size is measured as a whole. No success claim is based only on a
  thinner `bin/vj` while the same bytes were duplicated elsewhere.

## 2. Current architectural baseline

The completed release layout already has the correct first boundary:

```text
bin/vj, vjc, vjbuild, vjfmt, vjdoc  thin stable CLI tools
             |
             v
lib/libvj_core                         parser, semantics, IR, VM, runtime
             |
             +-- lazy --> lib/libvj_llvm_backend
             +-- lazy --> libexec/vj-linker
                         target-matched LLVM runtime and link inputs
```

`libvj_core` must remain the only shared owner of the live compiler/runtime
object graph. Lexer, parser, AST, semantic analysis, IR, VM, GC, module
resolution, and ordinary runtime services must not become independently
loadable libraries. Splitting those internal layers would introduce C++ object
ownership, exception/RTTI, allocator, and ABI hazards without eliminating the
mandatory LLVM payload.

The prior large static Linux candidate executable is historical evidence, not
the sizing contract for the current shared-core release. Before any extraction,
we must regenerate a comparable four-target report from current staged
artifacts. It must distinguish executable size, shared-library size, debug
information, link metadata, LLVM payload, and compressed archive size.

## 3. Target component model

```text
bin/vj
  Stable command parsing and dispatch only.

lib/libvj_core
  Canonical language and execution core: parser, semantics, IR, VM, GC,
  runtime, module system, and the stable public C ABI.

lib/libvj_llvm_backend
  Native code generation facade and target-matched LLVM loading. Mandatory in
  official packages, but loaded only by native-generation commands.

libexec/vj-linker
  Private bundle-relative LLD/link execution entry. Never discovered through
  PATH and never exposed as a user prerequisite.

lib/vj/libvj_network_backend
  Future on-demand HTTP/service/network implementation. It is requested only
  by commands or runtime features that need networking.

lib/vj/libvj_workflow_backend
  Future local workflow runtime, durable execution, and connector bridge. It
  is requested only by workflow commands; it is not a second VJ runtime.

lib/vj/libvj_observability_backend
  Future debug, profiler, tracing, and diagnostic exporters. It is absent from
  normal execution unless explicitly requested.

lib/vj/llvm/
  Target-matched LLVM shared libraries and data required by the LLVM backend.
```

The network, workflow, and observability library names above are proposed
package names, not an instruction to create empty libraries. They are created
only when a measured extraction task has an owning command surface and a real
acceptance test.

## 4. ABI and loader contract

All optional product modules use an internal C-compatible ABI. The ABI lives
under project-owned internal source, not under the public `include/vj/` API.

- Core passes opaque handles and fixed-layout C data only.
- No C++ AST, STL container, `std::string`, exception, RTTI, allocator, or
  ownership-bearing object crosses a module boundary.
- Each module exports one version-negotiated API entrypoint and declares its
  required core ABI range and target triple.
- The loader resolves a single package-relative location, validates ABI before
  retaining the handle, and reports missing, mismatched, or corrupt modules
  explicitly.
- There is no PATH search, system-library fallback, static fallback copy, or
  compatibility shim. A missing required module is an actionable error.
- Modules and their manifest hashes participate in the existing checksum,
  SBOM, signing, and macOS notarization gates.

## 5. Execution plan

### MOD-001: Establish a reproducible bloat baseline

**Status:** Complete (2026-07-20).

**Evidence:** [VJ Release Bloat Baseline, 2026-07-20](vj-release-bloat-baseline-2026-07-20.md)
and its three target-indexed JSON reports. The reports were generated from
extracted current candidate archives, not residual `dist/` stages. They
identify the exact duplicated LLVM/ICU payload in both `lib/` and
`libexec/vj-linker/lib/`, distinguish static native link inputs from runtime
libraries, record segment/symbol/dependency output, and capture the `vj run`,
Workflow VM, and `vj build` loader traces. The x86_64 trace is a Compose
structural baseline only; it is explicitly not native Linux x86_64 release
acceptance.

Generate a checked-in, target-indexed report for every accepted release target
and for the deferred Intel target when it resumes. The report must contain:

- compressed archive and unpacked package size;
- each CLI executable, shared library, LLVM library, linker input, debug
  artifact, and metadata file size;
- linker map/segment totals and the largest symbols or object contributors;
- runtime loader graph for `vj run`, `vj build`, workflow execution, and
  debug/profiler command paths;
- duplicate-content and debug-information accounting.

**Acceptance:** the report identifies actual bytes owned by core, LLVM/native
build, networking, workflow, diagnostics, and duplicated artifacts. No module
extraction starts from a guessed source of size.

### MOD-002: Enforce the thin CLI boundary

**Status:** Complete (2026-07-20).

**Evidence:** `scripts/checks/release/check_release_cli_module_boundary.py` is invoked by
`scripts/build/release/stage_artifacts.sh` for every staged target. It passed against
the extracted current `macos-aarch64`, `linux-aarch64`, and `linux-x86_64`
candidate archives. The gate requires all five stable tools to directly load
only `libvj_core` plus approved system libraries, requires the Linux
`$ORIGIN/../lib` RUNPATH, and rejects direct LLVM, private-linker, network,
Workflow, debug, profiler, or observability dependencies. The Linux x86_64
check is an ELF structural boundary check on this ARM host and is not a claim
of native x86_64 runtime acceptance.

Keep `bin/vj` and the other stable tools as dispatchers linked only to
`libvj_core`. They must not directly link LLVM, LLD, workflow, network, or
observability code.

**Acceptance:** linker and runtime loader reports prove the restriction on all
accepted targets; public CLI behavior remains unchanged.

### MOD-003: Normalize the native-build backend boundary

**Status:** Complete (2026-07-20).

**Evidence:** [VJ Release Linker Runtime Dedup Evidence](vj-release-linker-runtime-dedup-evidence-2026-07-20.md)
and its three target-indexed JSON reports. `stage_release_artifacts.sh` now
removes byte-identical private-linker runtime copies before relocation mutates
their rpaths, makes `ld.lld` / `ld64.lld` and any remaining private libraries
search the canonical bundle `lib/` relative path, and makes recursive linker
dependency staging reuse canonical files. The release gate rejects a remaining
private runtime that duplicates a canonical runtime or lacks that rpath.

Preserve `libvj_llvm_backend` and `libexec/vj-linker` as the mandatory but lazy
native-build subsystem. Move any residual native-codegen or linker ownership
out of core only where the bloat baseline proves it remains duplicated.

**Acceptance:** `vj run` loads no LLVM/LLD component; `vj build` succeeds with
only bundle-relative LLVM/LLD and staged link inputs on clean hosts.

### MOD-004: Extract network services only after ownership is measured

**Status:** Complete (2026-07-20).

**Evidence:** [VJ Release Network Backend Evidence - 2026-07-20](vj-release-network-backend-evidence-2026-07-20.md).
`libvj_core` now registers only stable network proxies and loads the one
package-relative `lib/vj/libvj_network_backend` implementation on first
network invocation. `libnet_backend.a` moved from public `lib/` to the
private linker sysroot used by `vj build`; no static runtime fallback remains.
Native macOS aarch64 stage/smoke evidence is complete. Linux aarch64 Compose
evidence is native; Linux x86_64 Compose evidence is explicitly emulated on
this ARM host. Whole-package size/startup deltas remain `MOD-007` work.

If the baseline shows network/service code materially inflating core, define
the internal network ABI and move that code to `libvj_network_backend`. The
core retains only a small request/response facade.

**Acceptance:** ordinary `vj run` cannot load the network backend; a real
network/service smoke loads it once, passes through the internal ABI, and has
explicit diagnostics for a missing or incompatible module.

### MOD-005: Extract workflow execution only after the local engine contract is stable

**Status:** Complete (2026-07-20).

**Evidence:** VJ Release Workflow Backend Evidence - 2026-07-20 (unavailable retained target: `vj-release-workflow-backend-evidence-2026-07-20.md`).
The core retains the Workflow IR and AST lowering contract while the optional
runtime now loads durable execution, orchestration, executor, and connector
ownership from the one package-relative `lib/vj/libvj_workflow_backend` module.
The native LLVM backend no longer links a second static workflow implementation.
Native macOS aarch64, native Linux aarch64 Compose, and Linux x86_64 Compose
structural evidence all passed the staged content, closure, and clean-PATH
workflow gates; the x86_64 result remains explicitly non-native on this ARM
host.

The Workflow Platform remains a separate product surface. When its local
runtime is ready for release integration, load it through
`libvj_workflow_backend`; Canvas remains a client of the workflow platform and
never loads native VJ components directly.

**Acceptance:** non-workflow commands do not load workflow code. Workflow
compile/run, durable local execution, cancel, and observation pass through the
same VJ IR/runtime contract without a second VM or a source-rewrite path.

### MOD-006: Extract diagnostics after execution ownership is stable

**Status:** Complete (2026-07-20; extraction rejected by the measured
ownership boundary).

**Evidence:** [VJ Release Observability Boundary Decision - 2026-07-20](vj-release-observability-boundary-decision-2026-07-20.md).
The current release has no independently shipped profiler/exporter command.
`vj debug` and `vj debug-server` are real stable-CLI command branches, but the
current server drives the complete compiler and VM debug object graph directly:
it creates and controls a `VjVM`, debugger, parser/AST, semantic analyzer, IR
builder, bytecode module, and hot-reload state. Moving that implementation to a
dynamic module today would either pass those live internal objects across the
module boundary or duplicate the compilation/debug runtime. Both contradict
the single-core ownership and C-compatible-ABI rules. The public profiler C
ABI is also already part of `libvj_core` and has no released on-demand command
surface. No empty observability module is created.

Move debugger, profiler, and optional exporters behind
`libvj_observability_backend` only after their command ownership and required
production diagnostics are measured.

**Acceptance:** satisfied conditionally: normal execution remains unaffected,
and no diagnostic backend is shipped until a production command can cross a
real opaque/fixed-layout boundary without splitting or duplicating the core
object graph.

### MOD-007: Package, security, and performance acceptance

**Status:** Complete for `linux-x86_64`, `linux-aarch64`, and
`macos-aarch64` candidate archives (2026-07-20).

**Evidence:** [VJ Release Modularization Candidate Acceptance - 2026-07-20](vj-release-modularization-candidate-acceptance-2026-07-20.md)
and its checked-in bloat and startup JSON evidence. The three newly staged,
newly packaged archives passed checksum, SPDX coverage, archive dependency
closure, clean-host execution, optional-module missing/symbol/ABI negatives,
and optional-module manifest-corruption rejection. Native macOS aarch64 and
native Linux aarch64 median startup improved against the same earlier candidate
archives; Linux x86_64 QEMU timing is recorded but excluded from native
performance acceptance.

This closes the current candidate scope only. It does not claim a four-target
production release: macOS x86_64 still requires native Intel acceptance, and
production macOS distribution still requires a configured Developer ID and
Apple notarization submission/Accepted record.

For every completed extraction, run the released archive rather than the
checkout and record:

- dependency closure and package-relative rpath/RUNPATH checks;
- clean-PATH command smokes with no Zig, package manager, global LLVM, or
  repository checkout;
- module-missing, wrong-symbol, ABI-mismatch, and corrupt-manifest negatives;
- checksums, SBOM coverage, signing, and notarization where applicable;
- cold-start and steady-state timing against the preceding baseline;
- total archive delta, unpacked delta, and duplicated-byte delta.

An extraction is rejected if it saves bytes only by duplicating runtime state,
adds an uncontrolled system dependency, or regresses ordinary `vj run` startup
by more than the approved per-target performance budget.

## 6. Delivery order and guardrails

Execute `MOD-001` through `MOD-007` in order. `MOD-004` through `MOD-006` are
conditional: they start only when the preceding measurement proves an owned,
on-demand subsystem warrants extraction.

Do not:

- split parser, semantic analysis, IR, VM, or GC into separate modules;
- add a static copy of a dynamically loaded subsystem as a fallback;
- make LLVM optional in an official package;
- load modules from PATH, the current working directory, or global developer
  installations;
- declare an archive smaller solely because bytes moved from `bin/vj` to
  `lib/`.

Rollback means publishing or rebuilding the preceding coherent package
revision. It never means retaining two live implementations of the same
subsystem inside one release.

## 7. Completion criteria

This plan is complete only when the measured baseline has led to justified
module boundaries, each accepted boundary has clean-host evidence, and the
published size report shows the whole-package result. The four-target
production release remains independently blocked by native `macos-x86_64`
acceptance and its production signing/notarization evidence.
