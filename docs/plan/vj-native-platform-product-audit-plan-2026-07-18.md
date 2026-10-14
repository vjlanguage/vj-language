# VJ Native Platform Product Audit and Closure Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-18  
**Scope:** VJ compiler, native toolchain, VM/runtime, developer tooling, editor integration, and release delivery.  
**Status:** Active product-readiness audit. The current open item is
`NATIVE-PLATFORM-002`; this document does not replace the grammar-contract
audit, Stage 9 release evidence, or the current product-direction and
portable-release authorities.

**Current release boundary:** Published native-release work is Linux/macOS on
`x86_64` and `aarch64`, triggered manually. Windows may remain implementation
coverage, but it is not a declared published-release target. The current
portable-release plan is
[`vj-release-distribution-architecture-plan-2026-07-18.md`](vj-release-distribution-architecture-plan-2026-07-18.md).

## 1. Objective

Establish whether VJ can be presented as a product-grade language platform comparable in product shape to an LLVM-based toolchain: a language front end, stable IR, optimization and code generation, runtime, tools, editor support, test system, and reproducible native releases.

The goal is not to replace LLVM. VJ owns the language, IR, optimizer, runtime, user tooling, and product workflow; LLVM remains the proven native machine-code backend.

## 2. Audit Rules

- A source file, public header, build target, or registered grammar rule is not proof of a shippable feature.
- A feature is `Verified` only after its real CLI/API path and focused product contract have passed on the declared target.
- A fallback that produces pseudo-native output must never be presented as native compilation.
- `placeholder`, `stub`, and `not implemented` markers are audit leads, not automatic defects; each must be classified as implemented, intentionally internal, excluded, or a release blocker.
- Grammar-contract status remains governed only by `docs/plan/vj-language-grammar-contract-audit.md`.
- Stage 9 status remains governed by its Stage 9 authority documents.

## 3. Static Baseline (2026-07-18)

| Surface | Count | Observation |
|---|---:|---|
| Core C++ implementation files | 187 | lexer 5, parser 32, semantic 17, IR 12, codegen 41, VM 34, runtime 32, REPL 7, tools 7 |
| Public C ABI headers | 161 | Broad public surface for compiler, runtime, VM, linking, codegen, and tools |
| First-level test domains | 36 | Includes parser, semantic, IR, codegen, VM, runtime, native, integration, e2e, security, fuzz, and stress lanes |
| Core files with explicit debt markers | 32 | Reconstructed controlled baseline in `vj-native-platform-debt-marker-baseline-2026-07-20.md`; all 32 controlled rows are classified as fixed, excluded, intentional/internal, or remaining product debt |

This is a source-level baseline only. It records discovered surface area and does not claim that every feature is currently executable or release-ready.

## 4. Capability Matrix

| Capability | Static finding | Product status | Required proof |
|---|---|---|---|
| Language front end | Lexer, hybrid RD/LL(*) parser, AST, semantic analysis, types, modules | Present; grammar contract remains active | Grammar authority task evidence and real CLI contracts |
| VJ IR | CFG, SSA, register allocation, diagnostic IR emission | Present | IR diagnostic-emission and optimization pipeline contracts |
| Optimization | Verified core passes; advanced pass APIs remain separately audited | Core pipeline verified | Per-pass semantic preservation and pipeline benchmark evidence |
| Bytecode execution | Bytecode emitter/verifier and main interpreter | Present | VM product-path contracts |
| JIT / tiering | Removed from the product/runtime boundary | Excluded from current release scope | A future implementation requires a proved VM-frame ABI, deoptimization, and state-recovery contract |
| Native code generation | LLVM backend, native codegen, linker, LLD, object formats, LTO, cache API | Present with release gate | Target-native LLVM build and executable smoke proof per supported target |
| WebAssembly | WASM backend | Present | Artifact validation and runtime/browser or WASI contract; no unverified optimizer contract |
| Runtime | GC, FFI, async, concurrency, memory, hot reload, profiling | Present | Runtime safety and lifecycle evidence on supported product paths |
| Developer tooling | `vj`, `vjc`, `vjbuild`, formatter, docgen, package tooling, REPL, debugger | Present | CLI command contracts and documentation alignment |
| Editor support | VS Code extension, LSP parser/diagnostics/symbols, debug adapter | Present but separate parser implementation | Extension grammar compatibility matrix and installed-extension smoke test |
| Test system | Unit through fuzz/security/e2e domains | Present | Release gate results with target, command, commit, and log evidence |
| Native delivery | Zig build, target packages, mandatory LLVM release gate, native CI workflow | In closure | Four target-native runner artifacts and provenance evidence |

## 5. Confirmed Product Gaps

### P0: Native output integrity

`vjc --emit-asm` and related native emission must not produce pseudo-assembly when LLVM is unavailable. Formal release builds already require target-compatible LLVM; the developer-facing CLI must enforce the same truthfulness.

**Exit criteria**

- LLVM-enabled builds produce target-native assembly, object code, LLVM IR, or executables.
- LLVM-disabled builds reject native emission with one actionable error and a nonzero exit status.
- No documentation or success output describes fallback text as assembly/native code.

### P1: Target-native release proof

The release package is product-valid only after every declared platform is built on a matching native LLVM runner, packaged, and smoke-tested from the produced archive.

**Declared target matrix**

| Target | Required environment |
|---|---|
| macOS arm64 | macOS arm64 runner with arm64 LLVM |
| macOS x86_64 | Deferred until a physical Intel Mac or manual `macos-15-intel` evidence is available; not part of the current candidate acceptance set |
| Linux x86_64 | Linux x86_64 runner with x86_64 LLVM |
| Linux arm64 | Linux arm64 runner with arm64 LLVM |

**Exit criteria**

- Each artifact build logs `VJ_HAS_LLVM=1` and links target-compatible LLVM libraries.
- Each archive contains the expected executable, runtime assets, version metadata, and checksums.
- Each unpacked archive passes `vj --version` plus a minimal compile/run smoke test on its native runner.

### P1: JIT and OSR claim boundary

**Resolved 2026-07-20:** the JIT, optimized JIT, tiering, speculation, OSR,
deoptimization, and JIT compile-scheduling sources and public APIs were removed.
The baseline emitter advertised a native target but always marked its entry ABI
unsupported, so the VM could only deopt back to interpretation. Native codegen
also retained an unimplemented JIT branch. VJ now exposes the verified bytecode
interpreter for runtime execution and LLVM/LLD for ahead-of-time native builds;
it makes no JIT/OSR product claim.

### P1: Tooling contract completeness

The test runner lifecycle hooks currently contain stub markers. Public CLI and tooling features must either execute correctly or be unavailable/documented as excluded.

**Exit criteria**

- `beforeAll`, `beforeEach`, `afterEach`, and `afterAll` have real behavior with ordering and failure tests, or are removed from the public contract.
- Linker diagnostics markers are classified and errors remain actionable on real failed links.

### P2: Language and editor contract convergence

The compiler grammar and the VS Code parser are separate implementations. Grammar-contract closure must be reflected in editor parsing, diagnostics, highlighting, and symbols.

**Exit criteria**

- Canonical positive grammar corpus is accepted by both parsers.
- Expected-negative corpus is rejected by both parsers with stable diagnostics.
- Installed extension uses the verified built parser, not an outdated workspace artifact.

## 6. Ordered Closure Plan

### Phase A: Truthful native output

1. Audit every `vjc` and `vj build` native-emission branch.
2. Remove pseudo-assembly/LLVM-IR success fallbacks from user-visible native output.
3. Add focused LLVM-present and LLVM-absent CLI contracts.
4. Record the observed results in this document and the release audit where applicable.

**Completion gate:** Native output is either genuine target-native output or a clear error.

### Phase B: Native release matrix

1. Validate each native CI runner label and LLVM installation command.
2. Build, package, unpack, and smoke-test one target at a time.
3. Store artifact checksums and build logs as release evidence.
4. Mark a target complete only after its produced archive passes on that target.

**Completion gate:** the full production matrix requires 4/4 target-native,
LLVM-backed artifacts. The current candidate gate is 3/3; macOS x86_64 is
explicitly deferred until native Intel evidence is available.

### Phase C: Runtime and tool debt classification

1. Create a bounded marker table for the 32 initially flagged files.
   - Progress (2026-07-20): the historical file list was not retained, so a
     reproducible source-only `32`-file baseline was reconstructed in
     `vj-native-platform-debt-marker-baseline-2026-07-20.md`. The baseline
     explicitly excludes nine literal-only matches. Historical finding: `NPD-003` was
     classified as a P0 release blocker: public `std.net`/`std.http` wrappers
     advertise native operations that their runtime deliberately reports as
     `not implemented`; the native pipeline treated that failure as expected.
     The issue is now fixed: unsupported public `std.net`/`std.http` wrappers
     were removed across the language, native backend registration, editor
     surface, examples, and native-pipeline contract. The focused native
     pipeline passed after its workflow-IR test-link dependency was restored.
     `NPD-004` is excluded from the public VJ contract after removal of the
     nonexistent `std.testing` API and focused `vj test` pass/fail evidence.
     `NPD-008` is fixed with a public API regression proving an unsupported
     target fails without emitting placeholder output. `NPD-006` excludes its
     synthetic symbol-provenance APIs while preserving real LLD failure output
     through `vj build`. `NPD-007` is fixed by removing the uncalled duplicate
     symbol-resolution subsystem and its public header; LLD remains the sole
     native-link resolution owner. `NPD-009` is fixed by removing the uncalled,
     incomplete archive-inspection ABI; LLD remains the sole archive consumer
     in the native link path. `NPD-010` is fixed: unavailable optimizer passes
     are no longer scheduled by default and explicit requests fail rather than
     reporting a fabricated successful run. `NPD-011` is fixed by removing its
     uncalled partial-evaluation prototype rather than scheduling incomplete
     specialization work in the product optimizer. `NPD-012` is fixed by
     removing the unconnected WASM optimizer prototype instead of claiming its
     placeholder transforms as backend capability. `NPD-013` is fixed by
     removing the unconnected calling-convention pseudo-ABI and preserving
     target ABI ownership at the native backend/FFI boundary. `NPD-014` is
     fixed by retaining only real diagnostic IR emission and removing the
     incomplete persistence/roundtrip ABI. `NPD-015` and `NPD-016` are
     intentional/internal: both parser paths deliberately reject reserved
     `typeof`, `instanceof`, `new`, and `delete` expressions because no
     semantic/runtime owner exists; their public references and the full grammar
     contract gate agree. `NPD-020` is fixed by removing its uncalled generic
     DFA/LL(1) prototype, leaving the active LL(*) adaptive predictor as the
     sole decision owner. `NPD-025` is fixed by removing its uncalled,
     incomplete FastVM prototype and verifying the supported main interpreter
     through a staged backend-aware VM test. `NPD-022` is fixed: its FFI test
     target now links the real network/workflow runtime dependencies; bounded
     scalar/direct-call execution, dynamic `libm` symbol binding, and explicit
     variadic/four-argument rejection are verified, while the fabricated
     native-callback API was removed. `NPD-023` is fixed: the apparent alias
     placeholder is the documented Pass 1 forward declaration; Pass 2 resolves
     the alias body, generic constraints/defaults, and resolved state after
     symbol collection. Parser coverage, semantic analysis, and primitive,
     imported-generic, and re-exported-generic VM contracts passed. The other
     10 rows remain. `NPD-001` is fixed: SQLite scalar and aggregate function
     registration now uses `sqlite3_create_function_v2` as the lifecycle owner,
     translates values through `VjDbValue`, copies string/blob results before
     callback return, and rejects invalid registrations. The database suite
     passed scalar, NULL/blob/string, aggregate-context, and rejection cases.
     `NPD-002` is excluded from the public C ABI: the uncalled mock client
     surface that returned a socket-not-implemented error was removed rather
     than retained as a second HTTP stack. The real VJ `std.net`/`std.http`
     contract remains runtime-backend owned. The HTTP unit suite, live VJ HTTP
     regression, and full build passed. `NPD-032` is intentional/internal:
     `BCDebugInfo` owns function-local metadata but does not promise a source
     location table, and the public debugger ABI already reports file/line only
     when available. The focused VM debugger suite passed. `NPD-005` is
     excluded publicly: the uncalled C test-watch CLI surface was removed, while
     the real `vj test --help` exposes no watch option. The full build passed.
     `NPD-017` is fixed: struct AST debug output now owns generic parameters,
     fields/defaults, methods, and accessors rather than reporting an
     unimplemented declaration. AST visitor coverage and the full build passed.
     `NPD-018` is fixed: all defined AST expression, statement, declaration,
     type, and pattern kinds have structural comparator coverage; unknown kinds
     now reject explicitly rather than reporting stale implementation status.
     AST comparison coverage passed `42/42` and the full build passed.
     `NPD-019` is excluded publicly: its empty AST interop translation unit and
     build/docs/policy references were removed because `include/vj/ast.hpp` and
     `src/parser/ast.cpp` already directly own the stable C ABI. AST clone
     coverage passed `40/40` and the full build passed. `NPD-021` is fixed:
     `:ast` now reports and controls the established REPL AST visualization
     path, with command coverage for on/off/toggle. REPL coverage passed
     `28/28` and the full build passed. `NPD-024` is excluded publicly: the
     unconfigured duplicate collection-VM registration ABI was removed, leaving
     standalone C collections and VM registration with separate single owners.
     Collection coverage passed `20/20`, VM coverage passed `58/58`, and the
     full build passed. `NPD-031` is fixed: VM state/dispatch remains in
     `vm.cpp`, and the bytecode loop remains in `interpreter.cpp`; VM coverage
     passed `58/58` and the full build passed. All `32` controlled native-debt
     rows are now classified with focused product-path evidence. The canonical
     dual-track ownership gate is current again: its release-driver assertions
     now match the `root_module` CLI wiring and `release_subpath` auxiliary-tool
     installation rules, and `check_dual_track_ownership_policy.py` reported
     `status=OK` before a successful full build.
     Remote release acceptance remains blocked by workflow publication, not by
     local packaging: on 2026-07-20 GitHub `main` exposed only the earlier
     manual four-target workflow, which rejects the current `release_channel`
     input and lacks the candidate/production staging and notarization
     contract. The reviewed local workflow must reach `main` before a manual
     candidate run can become current CI evidence. Production additionally
     requires native Intel macOS acceptance and Developer ID/notarization
     credentials.
2. Prioritize linker-diagnostic and test-lifecycle paths; JIT/OSR was removed
   after its product-path audit found no executable VM-frame ABI.
3. Fix root causes directly; do not add compatibility shims or fake success behavior.
4. Remove completed entries from the table only with focused execution evidence.

**Completion gate:** No live user-facing stub remains in a feature claimed for the prerelease scope.

### Phase D: Cross-surface product contracts

1. Complete grammar-authority tasks in document order.
2. Synchronize verified language contracts into the VS Code extension matrix.
3. Run the four-layer release audit from C++ core through VJ, Express, and vjblog.
4. Publish one release-readiness report referencing exact commands, artifacts, and commits.

**Completion gate:** No unresolved P0/P1 issue in the declared product scope.

## 7. Quantified Progress Dashboard

| Metric | Baseline | Current | Completion definition |
|---|---:|---:|---|
| Current candidate target artifacts | 3 | 3/3 target-native closure and clean-PATH smokes passed; three candidate archives and SHA256SUMS recomputation passed | 3 target-native package smoke passes and one final candidate package record |
| Deferred macOS x86_64 artifact | 1 | No native Intel evidence yet | Native Intel package smoke and formal package inclusion after the deferred target is resumed |
| Core debt-marker files | 32 | 32 classified: fixed, excluded from the public contract, intentional/internal, or retained as explicitly bounded product debt | 32 classified; all live P0/P1 markers closed or explicitly excluded |
| Native output truthfulness contracts | 0 recorded here | 1/1 verified | LLVM-present and LLVM-absent CLI contracts pass |
| Editor grammar matrix rows | 0 recorded here | 0 | All canonical grammar surfaces have compiler/editor evidence |
| Four-layer release audit layers | 4 | Existing audit active | All declared gates clear with current commit evidence |

## 8. Next Approved Task

**[x] NATIVE-PLATFORM-001: Make developer-facing native emission truthful.**

**Observed 2026-07-18:**

- LLVM-present build: `LLVM_CONFIG=/opt/homebrew/opt/llvm/bin/llvm-config zig build -Dinstall_aux_tools=true -Doptimize=ReleaseSafe` reported LLVM `22.1.8`, `VJ_HAS_LLVM=1`, and linked LLVM libraries.
- LLVM-present CLI proof: `vjc --emit-asm`, `vjc --emit-llvm`, `vj build --emit asm`, `vj build --emit llvm-ir`, and bytecode emission all succeeded against `examples/demos/hello.vj`. All five outputs were nonempty; the native artifacts contained no historical pseudo-output markers.
- LLVM-absent CLI proof: `zig build -Dllvm=false -Dinstall_aux_tools=true -Doptimize=ReleaseSafe` plus `install-vj-release` produced explicit `VJ_HAS_LLVM=0` binaries. Each of `vjc --emit-asm`, `vjc --emit-llvm`, `vj build --emit asm`, and `vj build --emit llvm-ir` failed nonzero with an LLVM-backend requirement error and created no `.s` or `.ll`; bytecode emission still succeeded.

**Root fix:** removed `vjc`'s IR-to-pseudo-output fallback; added an explicit `-Dllvm=false` build mode; made both `vj` and `vjc` define `VJ_HAS_LLVM=0` when unavailable; and made `vj build` reject native emission before native compilation.

**[ ] NATIVE-PLATFORM-002: Validate the native LLVM CI runner matrix.**

**Current evidence (2026-07-21):**

- The real build graph and release policy now agree on four Linux/macOS
  targets: `linux-x86_64`, `linux-aarch64`, `macos-x86_64`, and
  `macos-aarch64`. Windows remains implementation coverage only.
- `make check-release-supported-build-matrix` passed with status `OK` for the
  target inventory, canonical driver, public platform matrix, native-vs-cross
  verification split, and support-tier classification.
- The workflow source declares candidate targets for macOS arm64, Linux
  x86_64, and Linux arm64, and adds macOS x86_64 only for production. Its
  runner/LLVM checks validate host architecture, `llvm-config`, LLVM version,
  target compatibility, and the target-matched linker before packaging.
- The workflow's candidate/production target-selection contract now passes
  `make check-release-package-channel-contract`; the build job also enforces
  the production-only macOS x86_64 guard. The separate notarization contract
  passes `python3 scripts/checks/general/check_native_release_notarization_contract.py`.
- The release artifact contract now follows the real `build.zig` install graph:
  target output is `zig-out/<target>/bin/`, the stable tool bundle is staged
  under `<release-identity>/bin/`, and all inventory, bundle, smoke, and
  default-execution owners use that same path. The cross-surface checks passed:
  `make check-release-artifact-contract`,
  `make check-release-shipped-artifact-smoke`,
  `make check-release-default-execution-paths`, and
  `make check-release-supported-build-matrix`.
- GitHub manual runs `29745768460`, `29746611071`, and the latest candidate
  dispatch `29760991229` were rejected before runner allocation
  (`runner_id=0`, no steps). The latest check-run annotation explicitly says
  recent account payments failed or the spending limit must be increased.
  These runs provide no native runner, LLVM, package, or artifact evidence.
- Local evidence is sufficient for the current three-target candidate package,
  but Docker Linux execution is not proof that a GitHub native runner was
  allocated. macOS x86_64 remains deferred until a physical Intel Mac or the
  manual `macos-15-intel` runner is available.

**Status:** open. The policy and static matrix are corrected; NATIVE-002 is
not complete until at least one real configured native CI runner produces the
target-matched LLVM/build/package evidence. No release claim is inferred from
the blocked GitHub runs.

## 9. Current Release Reconciliation (2026-07-20)

The native-platform audit confirms that RLS-001 through RLS-007 have current
implementation/evidence records for the three-target candidate. The current
candidate release boundary is closed: Linux x86_64 was rebuilt in the
repository-owned Docker Compose `linux/amd64` environment, the three-target
candidate archives and SPDX SBOMs were generated, and all three extracted
archives passed clean-host smoke with an independent checksum verification.
macOS x86_64 remains deferred until native Intel evidence is available and is
not part of the current candidate. The remaining release-only boundary is the
four-target production checksum and publication after that deferred target is
resumed.

The detailed paragraphs below preserve dated release evidence and are
historical records. Their old “next RLS” wording must not be used to select a
new task; the current open audit task is `NATIVE-PLATFORM-002` above.

## Historical Release Evidence

**Current portable-release ordering:** `RLS-001`, `RLS-003`, `RLS-004`,
`RLS-005`, and the dependency-closure item in `RLS-005A` are complete for the
current three-target candidate scope. Candidate archives now contain a
target-native `RUNTIME-DEPENDENCIES.txt`; macOS aarch64, Linux aarch64, and
Linux x86_64 archive extraction each rebuilt and matched that inventory.
macOS loader paths are now rewritten to bundle-relative paths and an injected
absolute rpath is rejected. Linux x86_64 and aarch64 now have an explicit
`GLIBC_2.35` baseline, target-native ABI checks, and clean Ubuntu 22.04 archive
execution evidence. The relocated macOS candidate artifact has nested-library,
backend, and executable signature evidence. `RLS-005A` now has no unchecked
candidate-scope item: release-mode native builds reject development fallback
paths and passed the three target clean-host proofs. The next
release-distribution item in order was `RLS-006`: its shared `libvj_core`
boundary and stable `vj` CLI contract are now evidenced by real three-target
candidate archives. Each archive contains the shared core and passed
extracted-archive dependency closure, inventory, and clean-PATH native-build
smoke on its matching native host or Docker Compose target container. The
stable CLI proof additionally covers `--version`, `--help`, unknown-command
rejection, `run`, and `build` after the shared-core extraction. The next
`RLS-006` LLVM-specific native-codegen isolation behind
`libvj_llvm_backend` is now verified for the three-target candidate: ordinary
runtime execution loads only the shared core, while native build loads the
backend and bundled LLVM on demand. The ABI/version diagnostics and
target-correct backend failure handling are now verified on a fresh macOS
aarch64 stage. The loader uses only the bundle-relative backend location,
validates its API symbol and ABI before retaining the library handle, and has
real staged-bundle probes for missing backend, missing API symbol, and ABI
mismatch. The next ordered release-distribution task is `RLS-007`: publish
size and portability evidence for the current three-target candidate.
Fresh Docker Compose Linux x86_64 and aarch64 stages now also verify the
bundle-only backend `RUNPATH`, complete private linker sysroot, dependency
closure, and clean-PATH native-build smoke.
`macos-x86_64` remains deferred and is not part of this candidate completion.

`RLS-007` size evidence is now recorded for real three-target candidate
archives, including unpacked payloads, each shipped tool, bundled runtime
libraries, and SHA256SUMS. The expanded clean-host archive gate now records
the stable-tool command results for all three candidate targets. The next
candidate-scope RLS-007 item, SPDX SBOM publication, is now complete with
archive-bound per-target file coverage, licenses, and upstream provenance. The
next exact candidate-scope RLS-007 item is release notes covering platform
support, tool inventory, the bundled LLVM delivery model, and known
exclusions, and it is now verified in each final archive. The current
three-target candidate RLS-007 scope is closed. The remaining production-only
checksum and full portability evidence remain pending macOS x86_64 native Intel
acceptance. The manual production workflow now also requires an Apple
notarization `Accepted` JSON record inside the transported bundle and rebuilds
its manifest; `check_native_release_notarization_contract.py` passed locally.
The latest macOS aarch64 release-stage repair is also verified: Zig now reserves
Mach-O load-command space for the relocatable core and LLVM backend, removing
the prior `install_name_tool` header-padding failure. A fresh formal stage passed
content, dependency-closure, dependency-inventory, and stable-tool smoke gates.
`macos-x86_64` remains deferred and is not part of this candidate completion.
# Current target scheduling decision (2026-07-21)

macOS x86_64 generation and native acceptance are deferred until August 2026.
`NATIVE-PLATFORM-002` is deferred with it, and the current local candidate
audit covers Linux x86_64, Linux aarch64, and macOS aarch64 only. This does not
close `NATIVE-PLATFORM-002`, remove the four-target production requirement, or
claim Intel macOS evidence; all three release boundaries remain incomplete and
are excluded from the current local release.
