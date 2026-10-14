# VJ `build.zig` Modularization Proposal

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Status

Implementation plan, dated 2026-08-12; execution status updated 2026-08-13.

The structural migration is complete. Cross-target release verification remains
environment-dependent where the host does not provide a target-compatible LLVM
toolchain.

This proposal covers the source organization of the Zig build scripts. It does
not change the VJ compiler, VM, runtime, Workflow language, or release artifact
architecture. It does not replace
[`vj-release-modularization-design-2026-07-19.md`](vj-release-modularization-design-2026-07-19.md),
which covers runtime libraries and release-package modularization. This proposal
covers how `build.zig` itself should become a maintainable set of build modules.

## 1. Summary

VJ's current `build.zig` owns build configuration, platform detection, LLVM
detection, C/C++ source selection, third-party libraries, core libraries, tools,
Workflow tests, ordinary tests, benchmarks, examples, release steps, and PoC
targets.

Before this migration, `build.zig` was approximately 13,686 lines and contained
about 290 executables, 291 run artifacts, 331 named steps, 16 libraries, and 40
install artifacts. Continuing to append steps to one file reduced change
locality and made it increasingly difficult to verify the relationships among
test targets, shared libraries, and platform-specific linking.

After the migration, the root orchestration file is 531 lines; concrete build
domains and their source-selection logic live under `build/` while preserving
the public step and artifact catalogue.

This proposal combines useful practices from three mature Zig projects into a
VJ-specific design:

- Ghostty's root-orchestrator, build-domain-module, and shared-config/dependency
  pattern;
- ZLS's test registrar pattern, which moves large families of test steps out of
  the root entry point;
- Mach's capability-oriented build selection and dependency activation, while
  preserving VJ's existing default build behavior;
- Zig's official build-graph model, in which artifacts, run steps, install
  steps, test steps, and release steps are connected by explicit dependencies.

The goal is not to split `build.zig` into many shallow files. The goal is to
create a small number of deep Modules, each responsible for a complete build
domain.

## 2. Lessons from External Zig Projects

### 2.1 Ghostty: build domains and shared state

Ghostty's root `build.zig` imports a build package through
`@import("src/build/main.zig")`, then initializes configuration, shared
dependencies, executables, documentation, resources, tests, and release
artifacts. The root entry point primarily orchestrates the build rather than
containing every implementation detail.

References:

- [Ghostty `build.zig`](https://raw.githubusercontent.com/ghostty-org/ghostty/main/build.zig)
- [Ghostty `Config.zig`](https://raw.githubusercontent.com/ghostty-org/ghostty/main/src/build/Config.zig)

VJ should adopt:

- a `BuildContext` that carries the target, optimization mode, C/C++ flags,
  options, and shared artifacts;
- build-domain Modules such as `compiler_core`, `third_party`, `tests`, and
  `release`;
- a root `build.zig` that acts as an orchestration layer instead of a second
  source-file database.

VJ should not copy Ghostty's exact artifact model. Ghostty is centered on Zig
modules, a macOS application, and resource packages. VJ is a mixed C++20,
C-ABI, static-library, shared-library, LLVM, and independent-C++-test project,
so it needs its own artifact dependency model.

### 2.2 ZLS: test registrars

ZLS keeps artifact relationships in its main build entry point but delegates
test-case registration to separate files through functions such as
`addCases(...)`.

Reference: [ZLS `build.zig`](https://github.com/zigtools/zls/blob/master/build.zig)

VJ should adopt:

- one test-domain Module for each coherent test family;
- test Modules that register their own executables, run artifacts, and named
  steps;
- test Modules that reuse `vj_core`, `vj_workflow`, and third-party libraries
  instead of recreating them.

### 2.3 Mach: capability selection with constrained scope

Mach separates capabilities such as core, sysgpu, sysaudio, examples, and
libraries, and uses those capabilities to determine which dependencies enter
the build graph.

Reference: [Mach `build.zig`](https://github.com/hexops/mach/blob/main/build.zig)

VJ should adopt:

- treating tools, benchmarks, examples, release, and PoC targets as selectable
  build capabilities;
- keeping unrelated libraries out of a target's link closure when possible;
- expressing what is built separately from how it is built.

VJ must preserve:

- the current default `zig build` and `zig build test` behavior;
- existing `-Dxxx` option names and step names unless changed by a separate
  migration;
- current library ownership and source-of-truth rules.

### 2.4 Zig's build-graph model: explicit dependencies

The official Zig documentation describes the build system as a graph of
artifacts, modules, and steps rather than as a sequential shell script.

Reference: [Zig Build System](https://ziglang.org/learn/build-system/)

VJ should follow this model as a constraint: moving code between files must not
hide `dependOn`, library-linking, install-artifact, or runtime-loading
relationships.

## 3. Target Architecture

```text
build.zig
  ├── parse options, target, and optimize
  ├── create BuildContext
  ├── create shared dependencies and libraries
  ├── register build domains
  └── connect install, test, run, and release steps

build/
  ├── context.zig
  ├── options.zig
  ├── platform.zig
  ├── dependencies.zig
  ├── compiler_core.zig
  ├── runtime.zig
  ├── tools.zig
  ├── tests/
  │   ├── register.zig
  │   ├── frontend.zig
  │   ├── midend.zig
  │   ├── backend.zig
  │   ├── runtime.zig
  │   ├── workflow.zig
  │   └── lsp.zig
  ├── benchmarks.zig
  ├── examples.zig
  ├── release.zig
  └── poc.zig
```

### 3.1 Root entry point: `build.zig`

The root entry point should own only four categories of responsibility:

1. Read standard target, optimization, and project options.
2. Create `BuildContext`.
3. Create shared artifacts.
4. Call build-domain registration functions and aggregate top-level steps.

The root entry point should no longer contain thousands of concrete test-target
definitions, third-party source lists, or release commands.

### 3.2 `context.zig`

`BuildContext` is the single aggregation point for shared build state. It should
conceptually contain:

- `std.Build`;
- the resolved target and optimization mode;
- C and C++ platform flags;
- parsed and derived options;
- LLVM, SDK, and platform information;
- shared library and artifact references;
- top-level install, test, run, and release step references.

It should contain established build facts, not repeatedly probe the environment
or reparse options inside every Module.

### 3.3 `options.zig`

This Module should define and parse sanitizer flags, LLVM settings,
third-party-library switches, tool installation options, and release subpaths.
Historical rollback options are retired and must not be reintroduced.

It should handle configuration inputs and derived values only. It should not
create artifacts or modify step dependencies. Existing option names and default
values must remain unchanged.

### 3.4 `platform.zig`

This Module should own:

- C and C++ platform flags;
- macOS SDK, framework, and library paths;
- platform libraries;
- LLVM target-slice and platform-availability checks;
- release-target names and vendor-path mappings.

Other Modules should not independently invoke `xcrun` or `lipo`, or construct
platform-specific paths.

### 3.5 `dependencies.zig`

This Module should register third-party libraries and external build inputs,
including:

- raylib;
- libuv;
- CAF;
- cmark-gfm;
- libsodium, mbedTLS, and bcrypt;
- RE2 and Abseil;
- zstd, utf8proc, xxHash, and mimalloc;
- libhv, uSockets, and uWebSockets.

It should own how a dependency is obtained and built, but not decide which tool
or test uses it. Consumers should declare those relationships through
`runtime.zig`, `tools.zig`, or the relevant test Module.

### 3.6 `compiler_core.zig` and `runtime.zig`

The existing `addCompilerCore*` functions already have meaningful depth. They
should be moved as coherent groups into `compiler_core.zig`, not split into one
file per helper.

`runtime.zig` should create, from the shared core and third-party dependencies:

- `vj_core`;
- `vj_workflow`;
- `vj_native_link`;
- network, raylib, and libuv runtime libraries;
- Windows-specific core partitions.

The current library ownership and static-library link order must remain intact.
The build should not reorder the static-library closure merely to make the
source files look cleaner.

### 3.7 `tools.zig`

This Module should own the `vj`, `vjpm`, `vjc`, `vjbuild`, `vjfmt`, `vjls`, and
`vjdoc` targets.

Tool targets should consume the shared libraries created by `runtime.zig`
instead of adding private copies of compiler-core source files. This reinforces
the existing single-track C++ architecture.

### 3.8 Test Modules

Tests should be split by domain rather than by individual test file:

- `frontend.zig`: lexer, parser, grammar-contract, and frontend LSP tests;
- `midend.zig`: semantic analysis, IR, CFG, SSA, and optimizer tests;
- `backend.zig`: codegen, native, linker, and WASM tests;
- `runtime.zig`: VM, GC, concurrency, FFI, and memory tests;
- `workflow.zig`: Workflow VM/native, source lowering, snapshots, retry, and
  typed-Activity tests;
- `lsp.zig`: editor, diagnostics, formatter, and native/TypeScript parity tests.

Each test Module should:

1. create executables for its test domain;
2. configure the required include paths and libraries;
3. create run artifacts;
4. register named steps;
5. connect required aggregate steps to the main `test` step.

Test Modules must not modify global options, probe LLVM independently, or create
their own copies of third-party libraries.

### 3.9 `release.zig`, `benchmarks.zig`, `examples.zig`, and `poc.zig`

These are independent build domains:

- `release.zig`: release-all, candidate matrices, staging, and linker staging;
- `benchmarks.zig`: benchmarks, profiling, fuzzing, and performance tools;
- `examples.zig`: tutorials, demos, and example execution;
- `poc.zig`: third-party-library proof-of-concept targets.

They should not change the default build graph. They should register their
content only when the existing option or explicit step requests it.

## 4. Dependency Direction

```text
options ───────┐
platform ──────┼──> context
dependencies ──┘       │
                        ├──> compiler_core
                        ├──> runtime
                        │      └──> tools
                        ├──> tests/*
                        ├──> benchmarks
                        ├──> examples
                        └──> release
```

Constraints:

- `build.zig` may call every build-domain Module;
- `tests/*` may consume `runtime` and `compiler_core`, but neither may depend on
  test Modules;
- `tools` must not own a private compiler-core source graph;
- `release` may consume all artifacts, but business build Modules must not
  depend on `release`;
- `platform` and `options` must not create final executables;
- `dependencies` must not know individual test-step names.

## 5. Seams and Interface Principles

Each build-domain Module should expose a narrow registration interface that hides
its artifact details. Callers should need to know only:

- which shared inputs are required;
- which artifacts are returned or populated;
- which steps are created;
- whether those steps join an aggregate step by default;
- how missing dependencies or unsupported platforms are reported.

This creates a useful Seam: replacing Workflow test registration, changing a
third-party dependency source, or changing release staging should not require
editing the whole root `build.zig`.

Apply the deletion test to every proposed Module. If deleting
`build/tests/workflow.zig` would scatter thousands of lines of Workflow test
registration back into the root entry point, the Module has enough Depth. If a
file only forwards two or three lines, it should not exist as a separate Module.

## 6. Staged Migration

### M0: establish a baseline without changing implementation

- Record the current `zig build --help` step list.
- Record default build, default test, core Workflow-test, and release dry-run
  commands.
- Record existing working-tree changes so migration does not overwrite user work.
- Create a mapping of step names, artifact names, and default dependencies.

### M1: migrate test registration first

Extract `build/tests/workflow.zig` first. It has the highest repetition and is
relatively independent from core-library creation, making it the best place to
prove the ZLS-style registrar pattern.

Then migrate frontend, midend, backend, runtime, and LSP tests.

Acceptance:

- existing step names remain unchanged;
- no relevant step disappears from `zig build --help`;
- the default `zig build test` dependency set does not shrink;
- extracted targets retain the same link closure.

### M2: migrate benchmarks, examples, and PoC targets

These areas generally do not participate in the default core build, so they are
low-risk places to validate Module registration and capability selection.

### M3: migrate third-party dependencies and shared libraries

Move raylib, libuv, CAF, crypto, cmark, network-backend, and native-link
registration. Validate platform behavior and static-library link ordering one
domain at a time.

### M4: introduce `BuildContext` and centralized options

Extract `context.zig` and `options.zig` only after the earlier stages reveal the
actual shared state. Do not design a giant context containing every possible
field before the seams are proven.

### M5: migrate tools and release

Move tool targets and the release graph last, because they cross the most artifact
relationships and are most likely to expose hidden dependencies. Only then
should the root `build.zig` be reduced to its final orchestration role.

## 7. Non-Goals and Prohibitions

- Do not change existing `zig build`, `zig build test`, release, or individual
  test-step behavior.
- Do not change the compiler, VM, Workflow, C ABI, or native-runtime
  implementation.
- Do not restore legacy parsers, legacy Workflow helpers, or compatibility shims.
- Do not present third-party vendor directories as project-owned Modules.
- Do not replace the verified source-selection logic with automatic scanning of
  every source file.
- Do not create one Zig Module per test file.
- Do not sacrifice dependency-closure visibility merely to reduce the line count
  of `build.zig`.
- Do not duplicate target, flags, include paths, or linking rules across Modules.

## 8. Acceptance Criteria

### Structural acceptance

- The root `build.zig` contains orchestration and only genuinely shared
  foundational logic.
- Every Module has a clear Interface, Implementation, and error model.
- Module dependencies follow Section 4; tests do not flow back into core
  libraries, and release does not contaminate business builds.
- The deletion test confirms that extracted Modules provide real Locality and
  Depth rather than acting as forwarding layers.

### Behavioral acceptance

- Public step names do not unexpectedly disappear from `zig build --help`.
- Default `zig build` installation results remain unchanged.
- The scope of `zig build test` does not shrink.
- Workflow VM/native parity continues to be proven by the existing tests.
- Linux and macOS core builds, tool builds, tests, and release staging continue
  to pass.
- Windows-specific core partitions retain independent validation.

### Dependency acceptance

- Use `zig build --summary all` to inspect the real dependency graph of key
  targets.
- Compare source-file closures for core libraries, tools, and tests before and
  after extraction.
- Verify that optional backend, LLVM, network, and Workflow loading and install
  paths are unchanged.
- Missing libraries, unsupported platforms, and ABI mismatches remain explicit
  failures rather than silently falling back to another implementation.

## 9. Conclusion

VJ should not copy one Zig project's complete structure. It should combine the
strongest ideas:

> Use Ghostty to organize build domains, ZLS to organize test registration,
> Mach to organize capability selection, and VJ's own shared C++ artifact and
> platform-linking context to unify them.

The primary benefit is not turning 13,686 lines into a few smaller files. The
benefit is a build system made of understandable Modules, narrow Interfaces,
explicit Seams, meaningful Depth, and a verifiable dependency graph. Adding a
Workflow test, third-party library, or release target should then change the
corresponding Module instead of expanding the coupling surface of the root
`build.zig`.

## 10. Implementation Status

The structural migration is complete. The following domains now have real ownership
outside the root entry point:

- `build/options.zig` parses build options and preserves existing names and
  defaults.
- `build/context.zig` provides the narrow shared `BuildContext`: resolved
  target/optimization/flags, parsed option facts, LLVM facts, canonical tool
  entrypoints, release driver, and build revision. It contains no
  artifact-specific test or library references.
- `build/platform.zig` owns target-to-system-library mapping.
- `build/platform.zig` also owns LLVM environment discovery, host/target
  compatibility, and macOS native-library slice validation; the root entry
  point consumes one returned detection record instead of probing LLVM itself.
- `build/platform.zig` owns the public `platform-info` step and its diagnostic
  command, so platform presentation is not assembled in the root file.
- `build/compiler_core.zig` owns shared C++ source selection, vendor/runtime
  support, native-link helpers, and platform crypto helpers.
- `build/tools.zig` owns common tool construction and installation policy.
  Its shared tool Context now references `BuildContext` and carries only the
  tool-domain core artifact, so tool consumers do not receive a second copy of
  target, flags, LLVM, or installation configuration.
- `build/dependencies.zig` owns third-party network backend source selection,
  compilation, installation, and the flags needed by consumers.
- `build/runtime.zig` owns shared runtime/core artifact construction,
  optional backend wiring, native stdlib generation, and release/workflow
  installation steps. Its registration interface now consumes the shared
  `BuildContext` rather than repeating the complete option and LLVM field set.
- `build/release.zig` owns release matrices and linker staging.
  Its registration Context now references the shared `BuildContext`, keeping
  release target selection and LLVM linker staging on the same resolved facts
  as runtime and tools.
- `build/tests/workflow.zig` owns source-backed Workflow registrations. Its
  Context now consumes `BuildContext` and retains only the Workflow/core
  library dependencies.
- `build/tests/cpp20.zig` owns the five C++20 wrapper smoke-test domains. Its
  Context now consumes `BuildContext` and retains only the network library,
  platform-library list, and aggregate step.
- `build/tests/parser.zig` owns parser foundation/debug registrations and
  returns parser run nodes to contract gates. Its registration Context now
  references `BuildContext`, so parser tests no longer duplicate target,
  optimization, and C/C++ flag resolution.
- `build/tests/semantic.zig` owns semantic analyzer, lambda, linter, profiling,
  and auxiliary package/compiler/formatter registrations.
- `build/tests/semantic_errors.zig` owns semantic-error, type-guard, and
  infinite-loop registrations.
- `build/tests/midend_backend_runtime.zig` owns IR, optimizer, codegen,
  native-link, VM/runtime, concurrency, performance, and test-runner domains.
- `build/tests/lsp_contract.zig` owns native `vjls`, formatter, language
  contract, editor parity, and Stage 11 contract command registration.
  It consumes `BuildContext` for the build handle and retains only installed
  artifact and visualizer-run dependencies.
- `build/benchmarks.zig` owns benchmark and profiling domains.
  Its Context now references `BuildContext` and retains only benchmark-specific
  runtime libraries and install inputs.
- `build/examples_poc.zig` owns examples, parser fuzzing, and optional
  third-party PoC registration. Its Context now references `BuildContext` and
  retains only the shared VJ executable.
- `build/tests/frontend_runtime.zig` owns the lexer, utility, memory, parser,
  AST, syntax, and frontend runtime test registrations. Its Context now
  consumes `BuildContext` for target, flag, sanitizer, and LLVM facts.
- `build/tests/type_system.zig` owns type, type-checker, inference, and
  compatibility test registrations and now consumes `BuildContext` for all
  foundational build facts.
- `build/tests/semantic_errors.zig` now consumes `BuildContext`; its Context
  retains only aggregate-step and language-contract dependencies.
- `build/tests/module_stdlib_tools.zig` owns module, package, stdlib, REPL,
  vjls, and vjdoc registrations. Its Context now consumes `BuildContext` and
  retains only artifact and tool seams.
- `build/tests/aggregate.zig` owns the public named test-step catalogue,
  cross-domain test aggregation, crypto/path test registration, and static
  analysis step wiring. Its interface accepts grouped registrar results and a
  shared `BuildContext` rather than one field for every test executable or
  foundational build fact.
- `build/tests/standalone.zig` owns parser-bridge, stress, and security test
  artifacts whose source graphs do not fit the shared registrars; it consumes
  `BuildContext` for their common compilation facts.
- `build/l5_worker.zig` owns the isolated L5 worker executable and its
  dependency-closed install step, including sanitizer configuration.
- `build/tests/workflow.zig` owns the complete explicit source-backed Workflow
  case catalogue: 172 step-name literals and their executable/run/step
  registration calls now live beside the Workflow registrar.

The root file is now an orchestration boundary. It owns build-option selection,
the shared `run` and aggregate `test` steps, final cross-domain aggregation,
release target selection, and the top-level aggregate-step connection. LLVM
probing and platform information are owned by `platform.zig`; static analysis
is owned by `aggregate.zig`. The root no longer owns the large Workflow case
catalogue, third-party dependency registration, or shared runtime artifact
construction blocks. The remaining root code is retained where it provides
cross-domain coordination rather than a coherent independently-owned build
domain.

The shared-context seam is intentionally narrow: `BuildContext` carries facts
that are resolved once, while each domain continues to receive its own
artifact-specific inputs and returns its own artifact/step results. This avoids
turning context into an opaque dependency container and keeps link closures
reviewable at the registration call site.

Observed verification:

- `zig build --help` succeeds and exposes the public build-step catalogue.
- `zig build --help -Duse_third_party_all=true` succeeds and exposes the
  optional PoC capability catalogue.
- `zig build --summary line` succeeds with `Build Summary: 38/38 steps
  succeeded`.
- Source-backed Workflow lowering, host VM, and fan-out gates each pass with
  `12/12` build summaries.
- The extracted C++20 domain passes 45/45 semantic, 175/175 VM, 120/120
  runtime, 5/5 test-framework, and 173/173 IR assertions.
- After the second shared-context migration batch, semantic analyzer tests pass
  44/44 with `3/3` build steps, module tests pass 60/60 plus 31 edge cases
  with `5/5` steps, and the Workflow source-lowering gate remains `12/12`.
  The frontend, standalone, aggregate, LSP-contract, dependency, and C++20
  registrars all compile through the unchanged default graph.
- Parser foundation gates pass: 13/13 VJ grammar tests and 130/130 LL(*)
  tests, with complete `3/3` build summaries.
- `zig build test-ir --summary all` passes `3/3`; `test-vm` passes 79/79
  tests with `15/15` build steps; `test-native` passes 25/25 with `25/25`
  steps; semantic-error and type-guard gates pass with `3/3` summaries.
- `zig build test-vjls-transport --summary all` passes the native vjls stdio
  contract with `9/9` build steps.
- `zig build test-lambda-semantic --summary all` passes 21/21 tests with
  `3/3` build steps.
- `zig build test-module --summary all` passes 60 module tests and 31 edge
  case tests with `5/5` build steps.
- `zig build test-repl --summary all` passes 28/28 tests with `7/7` build
  steps.
- `zig build test-type --summary all` passes 58/58 tests with `3/3` build
  steps.
- `zig build test-crypto --summary all` passes 84 test cases (168 assertions)
  with `4/4` build steps.
- `zig build test_parser_bridge --summary all` passes its parser bridge lane
  with `3/3` build steps.
- `zig build test_memo_table --summary all` now passes all 14 memoization tests
  with `3/3` build steps after the parser registrar restored its owning
  `src/parser/memo_table.cpp` source closure.
- The parser registrar now consumes `BuildContext` directly; the parser bridge
  lane remains `3/3` after this seam migration. The documentation-example
  inventory was refreshed, and the language-contract command reaches its
  owning formatter grammar/source-corpus checks.
- `zig build test-security --summary all` passes 17/17 security tests with
  `3/3` build steps.
- The root source now contains only three direct artifact/step registrations:
  the shared `run` step/run artifact and aggregate `test` step. The isolated
  L5 worker, static analysis, platform information, and all concrete test-step
  registration are owned by build Modules.
- `build.zig` is 531 lines after moving the Workflow catalogue, L5 worker,
  static analysis, and platform information;
  the complete Workflow registrar is 1,438 lines in its domain-owned Module.
  The migration
  preserves the 172 Workflow step-name literals from the pre-extraction root
  source with no missing or additional names.
- `zig build test-workflow-source-lowering --summary all`,
  `test-workflow-source-vm-host`, `test-workflow-source-vm-cancel`, and
  `test-workflow-source-vm-try` each pass with `12/12` build steps after the
  catalogue extraction.
- `zig build platform-info --summary all` passes with `2/2` build steps.
- `zig build analyze --summary line` passes with `2/2` build steps; its command
  is now registered by `build/tests/aggregate.zig`.
- `build/context.zig` is consumed by `build/runtime.zig`; the default build,
  module tests, and representative Workflow test all pass after replacing the
  runtime's repeated option/LLVM context fields with one shared context
  reference. The context also centralizes canonical tool entrypoints and the
  release LLVM bin directory for downstream registrations.
- All concrete test and tool registrars now consume `BuildContext` for shared
  target/optimization/flag and option facts. The one intentional exception is
  `build/l5_worker.zig`, whose minimal Context remains dependency-closed so its
  cross-target sanitizer lane does not depend on the full LLVM/runtime graph.
- `build/tools.zig` now consumes the same context through the runtime-produced
  tool seam; `zig build test-repl --summary all` passes `7/7` and
  `zig build test-vjls-transport --summary all` passes `9/9` after this
  migration.
- `build/release.zig` now consumes the shared context directly; the default
  build remains `38/38`, `platform-info` remains `2/2`, and the isolated L5
  worker remains `3/3` after the release-context migration.
- Benchmark and examples/PoC registration consume `BuildContext` without
  changing the default graph; `zig build --help -Duse_third_party_all=true`
  remains successful and the default build remains `38/38`.
- `zig build test-type --summary line` passes `58/58` tests with `3/3` steps,
  and `zig build test-semantic-error --summary line` passes `24/24` tests with
  `3/3` steps after their Context migration.
- `zig build test-path --summary all` passes 46 tests and 92 assertions with
  `3/3` build steps. The test target uses the platform layer for environment
  access while excluding its legacy duplicate filesystem definitions, leaving
  the public filesystem API owned by `src/stdlib/path.cpp`.
- `zig build l5-worker-only -Dl5_worker_only=true -Dtarget=x86_64-windows-gnu
  --summary all` passes with `3/3` steps, proving
  the dependency-closed worker seam remains independently cross-targetable.
- The release graph policy checks now read the owning Modules instead of
  assuming that release registration remains in the root file:
  `check_release_platform_matrix.py`, `check_release_target_inventory.py`, and
  `check_release_target_verification_policy.py` all pass with `status=OK`.
- The aggregate release-policy lanes remain module-aware after the extraction:
  `make check-release-default-execution-paths`,
  `make check-release-artifact-contract`,
  `make check-release-supported-build-matrix`, and
  `make check-release-candidate-build-matrix` all pass. Their focused scripts
  now inspect `build/context.zig`, `build/runtime.zig`, `build/release.zig`,
  `build/benchmarks.zig`, and `build/examples_poc.zig` according to ownership
  instead of treating `build.zig` as a monolithic source of truth.
- The source-of-truth audit is also module-aware: `make
  check-release-build-target-source-audit` passes after its release and dev/test
  child checks were moved to `build/runtime.zig`, `build/release.zig`,
  `build/tools.zig`, and the owning test Modules. The LLVM backend contract
  checker now reads `build/runtime.zig` and correctly isolates its remaining
  independent loader-policy failure instead of reporting missing root-file
  anchors.
- Current-host build evidence remains green after the audit: `zig build
  --summary line` passes `38/38`, `zig build test-path --summary all` passes
  46 tests and 92 assertions with `3/3` steps, and
  `zig build release-macos-aarch64 --summary line` passes `3/3` with target-
  native bundled LLD validation.
- The representative benchmark ownership lanes now build from their extracted
  module registrations: `zig build bench-cli -- -i 1 -q` and
  `zig build bench-module -- -i 1 -q` both execute successfully, and their
  focused release policy checks report `status=OK`. The JSON and Express
  benchmark closures also compile after the modular source-graph audit; the
  JSON lane then reaches its existing semantic fixture failure in
  `tests/bugs/testJsonNativeValuesRegression.vj` (`any` passed where `string`
  is required), while the Express lane reaches its executable run. This
  separates build-graph closure from the remaining language-semantic fixture
  issue instead of hiding it in the root build file.
- `zig fmt --check build.zig build/*.zig build/tests/*.zig` and
  `git diff --check` pass.

The release closure check was attempted with
`zig build release-linux-x86_64 --summary line`. Vendor preparation completed
through zstd, Abseil, RE2, and both cmark-gfm static libraries. The release
vendor script now builds and copies only the headers and archives consumed by
the VJ release, avoiding the unrelated cmark-gfm CLI target. The release then
stopped at the existing target-toolchain gate: the macOS host has a native
LLVM 18 installation, but no LLVM toolchain compatible with the requested
`x86_64-linux-gnu` target. This is an environment/toolchain closure blocker,
not a build-module regression. A Linux-host or otherwise target-compatible
LLVM environment is still required for final release verification.

The current-host macOS lane was initially stopped at `42/46` by two existing
`vjc.cpp` defects: the missing target-triple parser and C++ `main` being placed
inside an `extern "C"` block. The defects were fixed at their owning tool
source seam: `vjc.cpp` now uses the same target spelling matrix as the main CLI
and keeps its implementation, including `main`, on C++ linkage. The rerun
`zig build release-macos-aarch64 --summary line` now passes with `3/3` steps,
including the target-native bundled LLD staging.

Known non-regression issues: the full `zig build test` aggregate currently
exposes existing owning-domain failures, including formatter
grammar/source-corpus checks. The generated
documentation-example inventory was refreshed and its contract now passes
(`41/41` contract candidates and `10/10` grammar candidates). The remaining
failures are test and language/tooling failures,
not build-file compilation failures. The standalone `test-stress` lane also
exposes two pre-existing stress assertions (the host's measured lexer rate and
the malformed-input error count); the step registration and executable build
both succeed. The test-path source closure is now explicit: the shared
platform registrar provides an opt-out for its legacy filesystem section when
`src/stdlib/path.cpp` is the owning implementation, while retaining the
platform environment functions needed by home-directory expansion.
The explicit `test-fuzz-parser` lane also retains existing source/fixture
errors (`source` undeclared, AST pointer type mismatch, and a missing
diagnostics header); its failure is not caused by Context migration.

Remaining verification work is explicitly bounded:

1. Re-run the Linux release closure in an environment with target-compatible
   LLVM; vendor preparation itself is now proven through the static library
   boundary. The current-host macOS ARM release closure is complete at `3/3`.
2. Retain the current root orchestration boundary; no further split is
   required merely to reduce line count.
3. Keep the existing formatter grammar-coverage failure assigned to its
   grammar/formatter owner rather than masking it in the build refactor.
