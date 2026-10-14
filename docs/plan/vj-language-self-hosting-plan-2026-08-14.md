# VJ Language Self-Hosting and Bootstrap Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Proposed long-term plan
**Date:** 2026-08-14
**Scope:** VJ compiler/toolchain dogfooding, shadow frontend, bootstrap subset,
stage1/stage2 compiler construction, reproducible self-hosted releases, and
optional migration of compiler components from C++20 to VJ

## 1. Executive decision

VJ should eventually compile a substantial part of its own compiler and
toolchain, but self-hosting must be approached as a staged engineering
program, not as a repository-wide rewrite.

The current C++20 implementation remains the production compiler and runtime
until a replacement component has equivalent parser, semantic, IR, VM/native,
diagnostic, performance, and platform evidence. The first self-hosted VJ
components should be tools and the language frontend. The GC, native runtime,
platform ABI, LLVM integration, and other low-level components remain C++
owners until a separate migration decision is accepted.

The target is not “all source files are written in VJ.” The target is:

1. VJ is used to build and release VJ itself;
2. VJ tools are maintained and tested by the VJ compiler;
3. a VJ-written compiler frontend can reproduce the canonical compiler
   contract;
4. a stage1 compiler can build the VJ compiler from VJ sources;
5. a stage2 compiler can rebuild the same toolchain and pass the release gate;
6. a clean environment can reproduce the supported VJ toolchain from a
   documented stage0 artifact.

This plan is independent from the current `WF-LANG-*` queue. Workflow becomes
an important build/release orchestration tool during the dogfooding phases, but
the compiler bootstrap root must always retain a non-circular stage0 path.
Self-hosting remains a proposed stream until the promotion gate in Section 8
is explicitly accepted by the foundation owner. Its task IDs do not become the
next foundation task merely because they are numerically available.

The executable breakdown is maintained in
[`docs/plan/vj-language-self-hosting/`](vj-language-self-hosting/README.md).
The directory contains one subplan for each `VJ-BOOT-001` through
`VJ-BOOT-033`, with task tables, dependencies, evidence-chain requirements,
completion tables, and rollback rules. The subplan directory is the execution
index; this document remains the long-term direction and milestone authority.

## 2. External precedent and interpretation

Self-hosting means using an older compiler to build a newer compiler. It does
not mean that the first compiler was originally written in the same language.
Rust documents this explicitly: its early compiler was written in OCaml, while
modern Rust uses a stage0 compiler to build stage1 and stage2 artifacts.
See the [Rust bootstrap guide](https://rustc-dev-guide.rust-lang.org/building/bootstrapping/what-bootstrapping-does.html).

Go uses a similar staged approach: an older Go toolchain builds the new
toolchain, then the new toolchain rebuilds itself. See the
[Go bootstrap documentation](https://go.dev/src/cmd/dist/README).

Zig demonstrates that a self-hosted compiler can still use a documented
bootstrap base and system toolchain rather than claiming zero external
dependencies. See the [Zig overview](https://ziglang.org/learn/overview/).

VJ should therefore adopt staged bootstrap terminology and evidence instead of
claiming self-hosting merely because one utility has been rewritten in VJ.

## 3. Current VJ baseline

The current production direction is:

```text
VJ source
  -> C++20 lexer/parser and shared AST
  -> C++ semantic analysis
  -> Workflow IR or normal compiler IR
  -> C++ VM/native runtime
  -> Zig build and packaging orchestration
```

The existing C++ implementation owns the following high-risk boundaries:

- LL(*) parser and grammar contract;
- AST spans, cloning, and comparison;
- semantic/type analysis;
- normal IR and Workflow IR;
- VM/native parity;
- generational GC and runtime ownership;
- LLVM/native emission;
- public C ABI;
- workflow runtime, suspension, retry, and state primitives;
- platform-specific libraries and release linkage.

These are not to be replaced just because self-hosting is a desirable
direction. Each component needs a separate owner, parity matrix, migration
gate, and rollback path.

## 4. Definitions

### 4.1 Dogfooding

VJ source is used for tools or release workflows, but the production compiler
does not yet depend on compiling those tools with a VJ-written compiler.

### 4.2 Shadow implementation

A second implementation consumes the same source and contract as the C++
implementation. It is compared against the C++ result but is not yet the
production path.

### 4.3 Bootstrap subset

A deliberately limited VJ language/library surface that can be compiled
without depending on the not-yet-built compiler components.

### 4.4 Stage0

An existing trusted VJ compiler binary used to build the next compiler stage.
Stage0 is a release artifact, not a source-level claim that the toolchain is
already self-hosted.

### 4.5 Stage1

The current VJ compiler sources compiled by stage0.

### 4.6 Stage2

The same VJ compiler sources compiled by stage1. Stage2 is the first compiler
candidate built by a compiler produced from the current source tree.

### 4.7 Stage3 / fixed-point check

An optional rebuild of the compiler using stage2, followed by artifact,
behavior, and deterministic-output comparison. A byte-identical binary is not
required on every platform, but semantic and normalized artifact equivalence
is required.

## 5. Architectural target

The intended long-term split is:

```text
VJ-written layer
├── lexer and grammar tools
├── parser / AST frontend
├── formatter
├── LSP analysis frontend
├── test and benchmark tools
├── package/release tools
├── semantic analysis candidates
└── compiler orchestration

C++20-owned layer initially
├── GC and object layout
├── VM and native runtime
├── platform ABI and FFI ownership
├── LLVM/native emitter
├── low-level concurrency/runtime primitives
└── compatibility and bootstrap host

Shared contracts
├── source grammar contract
├── serialized AST/diagnostic contract
├── normal IR contract
├── Workflow IR contract
├── C ABI
└── VM/native parity matrix
```

VJ code may call C++ through the stable public C API, but self-hosting work
must not depend on private C++ headers or compiler-internal object layouts.

## 6. Task catalog and execution waves

The task IDs are stable references and are not an execution order. The
authoritative execution order is the topological wave model below. A task may
start only when every prerequisite in its wave and dependency graph is closed.

### Wave 0 — Authority, ownership, and stage policy

Complete the policy slices of `VJ-BOOT-001`, `VJ-BOOT-027`, `VJ-BOOT-030`, and
`VJ-BOOT-032`. Freeze the scope, component matrix, bootstrap language version,
and command semantics before building a stage1 or stage2 compiler. The
implementation slices of `030` and `032` remain in later waves.

### Wave 1 — Artifact, ABI, and evidence contracts

Complete `VJ-BOOT-002`, `VJ-BOOT-003`, `VJ-BOOT-006`, and `VJ-BOOT-007`.
Separate stage0 artifact definition from the later bootstrap-driver
implementation. At this point the contracts may exist without claiming that a
bootstrap build is operational.

### Wave 2 — Dogfooding and bootstrap driver

Complete `VJ-BOOT-004`, `VJ-BOOT-005`, and `VJ-BOOT-028`. The driver must consume
the stage matrix and command profiles, while retaining an independent stage0
fallback.

### Wave 3 — Shadow frontend and bootstrap subset

Complete `VJ-BOOT-008` through `VJ-BOOT-014`, plus the implementation slices of
`VJ-BOOT-029` and `VJ-BOOT-030`. The VJ compiler source must declare its
bootstrap language version and compiler-support runtime dependencies.

### Wave 4 — Stage1, stage2, and fixed-point verification

Complete `VJ-BOOT-015` through `VJ-BOOT-018` and `VJ-BOOT-033`. Stage labels,
input manifests, deterministic library rules, and performance measurements are
required before any ownership migration decision.

### Wave 5 — Ownership migration and release verification

Complete `VJ-BOOT-019`, `VJ-BOOT-020`, and `VJ-BOOT-023` through
`VJ-BOOT-025`, plus `VJ-BOOT-031`. These tasks may
promote VJ-owned tools or frontend components only after the release and
diverse-bootstrap gates pass.

### Wave 6 — Boundary review and future migration selection

Complete `VJ-BOOT-021`, `VJ-BOOT-022`, and `VJ-BOOT-026`. Semantic, IR, backend,
GC, and runtime migration remain separate decisions and must not be inferred
from stage2 success.

The detailed task descriptions follow.

### VJ-BOOT-001 — Freeze the self-hosting scope and ownership map

Inventory compiler, runtime, build, tooling, and release components. Classify
each as `VJ-candidate`, `C++-owned`, `shared-contract`, or `deferred`.

**Acceptance:** the repository contains an owner table with source directories,
public interfaces, test gates, platform requirements, and rollback owner for
every compiler/toolchain component. No task can claim migration merely from a
file count or line-count percentage.

### VJ-BOOT-002 — Define the stage0 artifact contract

Specify what a stage0 distribution contains:

- `vj` compiler binary;
- standard library and compiler support modules;
- target-matched native libraries;
- build metadata and ABI versions;
- source revision and compiler identity;
- platform and architecture;
- checksums and signature metadata.

**Acceptance:** a stage0 archive can be installed in a clean directory,
located without the source tree, and used to build a known VJ fixture. Missing,
wrong-target, stale, or ABI-incompatible stage0 inputs fail with explicit
diagnostics.

### VJ-BOOT-003 — Add bootstrap metrics and reproducibility evidence

Record stage duration, compiler inputs, cache state, generated artifacts,
source revision, target, and environment. Define three reproducibility levels:

- `R1`: semantic equivalence, including compiler behavior and test results;
- `R2`: normalized source, AST/IR, manifest, and artifact equivalence;
- `R3`: byte-for-byte archive or binary identity where the platform permits it.

Platform signatures, linker metadata, and installer formats may be excluded
from `R3` only through an explicit normalization rule.

**Acceptance:** two clean stage0 builds produce a comparable evidence bundle;
the bundle distinguishes semantic mismatch, artifact timestamp noise, linker
variation, and dependency drift. No “bootstrap passed” claim is accepted
without the recorded input manifest.

### VJ-BOOT-004 — Establish VJ toolchain dogfooding

Write bounded VJ tools for repository inventory, fixture discovery, command
dispatch, benchmark collection, and release manifest generation. Keep the
existing shell/Zig/C++ tools as fallback during this phase.

**Acceptance:** the VJ tools run through the current production `vj` binary on
macOS and Linux, have positive/negative tests, and are used by at least one
non-blocking CI or local release workflow. Failure of a VJ tool cannot make
the compiler unrecoverable.

### VJ-BOOT-005 — Move VJ release and verification orchestration to Workflow

Use the native Workflow language to express build matrices, VM/native parity,
formatter/LSP checks, package assembly, artifact hashing, and release
promotion. Keep a minimal stage0 shell/Zig entrypoint that can run when the VJ
workflow runner is unavailable.

**Acceptance:** the release workflow builds VJ on the supported macOS and
Linux targets, records each Activity result, retries only declared operations,
preserves failure identity, and produces a reproducible release manifest. The
bootstrap root remains executable without first compiling the workflow source.

### VJ-BOOT-006 — Define the compiler-facing C ABI subset

Expose only the stable operations required by VJ-written tools:

- VM creation and destruction;
- module loading;
- source compilation;
- diagnostics retrieval;
- typed value conversion;
- file and process ownership where already public;
- explicit allocation and release functions.

**Acceptance:** a VJ tool can use the public ABI without private C++ types.
ABI version mismatch, invalid handles, repeated release, and shutdown are
tested. The ABI remains usable by C, Rust, Go, and scripting-language FFI
adapters.

### VJ-BOOT-007 — Define canonical serialized frontend artifacts

Define stable interchange forms for tokens, AST summaries, diagnostics,
formatted source, symbol inventory, and source spans. These artifacts are for
comparison and tooling; they do not replace the production AST or IR without
an accepted version change.

**Acceptance:** the C++ frontend can emit canonical artifacts, and tools can
compare them across VM/native and platform runs. Ordering, spans, identifiers,
generic bindings, workflow control identity, and diagnostics are preserved.

### VJ-BOOT-008 — Implement the VJ shadow lexer

Implement a VJ lexer that consumes the formal grammar/token contract and emits
the canonical token stream. Start with source files used by the compiler and
tooling, then expand to the full canonical corpus.

**Acceptance:** C++ and VJ lexers agree on token kind, spelling, source span,
indentation, comments, literals, and error boundaries for the full tracked
corpus. Expected rejects remain rejects. The VJ lexer is initially shadow-only.

### VJ-BOOT-009 — Implement the VJ shadow parser and AST builder

Build a VJ parser for the ordinary language first, then the native Workflow
grammar. Reuse the formal grammar contract and preserve source-backed AST
spans, cloning, comparison, declarations, effects, and structured controls.

**Acceptance:** parser differential tests compare C++ and VJ outputs for
positive and negative corpus files. The comparison covers nested blocks,
generics, nullable types, imports, Activity declarations, workflow controls,
recovery diagnostics, and formatter round-trips. No parser path is selected
because it is easier to implement than the authoritative grammar order.

### VJ-BOOT-010 — Implement VJ formatter and LSP shadow consumers

Use the VJ frontend artifacts to implement formatter and diagnostic consumers.
The production editor path still uses the C++/native parser until the shadow
implementation satisfies the parity gate.

**Acceptance:** `vjfmt` and `vjls` shadow runs preserve open-document overlays,
imports, source spans, semantic diagnostics, workflow controls, and negative
fixtures. macOS and Linux corpus results match the production path within the
documented diagnostic-normalization rules.

### VJ-BOOT-011 — Define the bootstrap language subset

Freeze the subset that the first VJ-written compiler tools may use. It must be
large enough for compiler data structures and file processing but small enough
to be supported by the existing compiler without compiler-private extensions.

Initial candidates include functions, modules, structs, enums, arrays,
deterministic maps, errors, pattern matching, basic generics, file I/O, and
process execution. Workflow syntax is optional for the compiler core and must
not be required for stage0 startup.

**Acceptance:** the subset has a grammar list, standard-library list, target
matrix, forbidden features, negative fixtures, and a compatibility policy. A
source file is not admitted merely because the current C++ compiler happens to
accept it.

### VJ-BOOT-012 — Build the bootstrap standard-library slice

Implement the VJ modules needed by the bootstrap tools: strings, byte buffers,
arrays, maps, paths, files, process execution, JSON/canonical serialization,
diagnostics, and deterministic hashing.

**Acceptance:** each module has VM/native parity, ownership tests, malformed
input tests, clean-environment tests, and a documented C ABI dependency list.
No module may silently fall back to a helper process when the API contract
requires native behavior.

### VJ-BOOT-013 — Compile the shadow frontend with the current VJ compiler

Move the VJ lexer, parser, AST builder, formatter, and comparison tools into a
VJ-owned source tree that the current C++ compiler can compile as ordinary VJ
programs.

**Acceptance:** the existing `vj` binary builds and runs the complete shadow
frontend. The same source can run through VM and native paths. The output is
compared with the C++ frontend on the canonical corpus and no private C++ API
is required.

### VJ-BOOT-014 — Create the first `vj-bootstrap` compiler tool

Package the current compiler's ability to compile the bootstrap subset into a
small, relocatable toolchain. It may still contain a C++ implementation, but
its entrypoint, module loader, diagnostics, and artifact contract must be
stable enough to serve as stage0.

**Acceptance:** `vj-bootstrap` builds the VJ-written shadow frontend in a clean
environment on macOS arm64 and Linux arm64/x86_64 where the existing native
gates are supported. Its version, target, ABI, and input manifest are recorded.

### VJ-BOOT-015 — Build stage1 from VJ compiler sources

Use the stage0 artifact to compile the VJ-written frontend and compiler
orchestration sources. Keep the C++ backend/runtime linked through stable
contracts where migration is not yet complete.

**Acceptance:** stage1 compiles the same bootstrap source set, produces the
same canonical frontend artifacts as the production C++ path, and passes the
full bootstrap subset test matrix. Stage0 and stage1 failures are classified
separately.

### VJ-BOOT-016 — Add stage1 compiler self-rebuild

Use stage1 to compile the same VJ compiler sources again and produce stage2.
Add explicit stage labels to build outputs and diagnostics so a stage cannot
be mistaken for a release compiler.

**Acceptance:** stage2 builds from stage1 without using the source-tree
production compiler for the VJ-owned components. Stage2 passes parser,
formatter, LSP, VM/native, workflow compiler, and release-manifest checks for
the accepted scope.

### VJ-BOOT-017 — Establish frontend differential and fixed-point gates

Compare stage0, stage1, stage2, and the C++ production frontend across:

- token streams;
- AST and source spans;
- diagnostics;
- symbol and type summaries;
- normal IR;
- Workflow IR and artifact digest;
- formatter output;
- generated release metadata.

**Acceptance:** all differences are either zero or listed in a versioned,
reviewed normalization file. A compiler change that changes stage2 output
without a corresponding contract/test update fails the gate.

### VJ-BOOT-018 — Add stage3 and clean rebuild verification

Optionally compile the toolchain with stage2 again, run the fixed-point checks,
and rebuild in a clean relocated directory with empty caches and controlled
environment variables.

**Acceptance:** stage3 has no unexplained semantic differences from stage2;
relocated builds do not read the source checkout, user home caches, or
developer-only tools. Timestamps, paths, and host-specific linker noise are
normalized rather than ignored wholesale.

### VJ-BOOT-019 — Migrate compiler tools to VJ ownership

After stage2 is stable, promote selected tools from shadow implementations to
the maintained VJ source of truth:

- formatter;
- grammar inventory/checker;
- test runner;
- benchmark runner;
- documentation indexer;
- release manifest generator;
- workflow fixture tooling.

**Acceptance:** every promoted tool has a VJ source owner, VM/native parity,
stage0/stage1/stage2 build coverage, and a C++ fallback policy. Removing the
old implementation is a separate decision, not an automatic consequence of
the VJ version passing once.

### VJ-BOOT-020 — Migrate the frontend production owner

Promote the VJ lexer/parser/AST frontend only after the differential gate has
been stable across at least one complete release cycle. Keep the C++ frontend
available as a verification or emergency fallback until the next release.

**Acceptance:** production compile, formatter, LSP, documentation, workflow,
and diagnostics paths consume the VJ frontend. The C++ implementation remains
usable for differential tests. Source spans, error recovery, import behavior,
generic resolution, and workflow grammar are unchanged unless separately
versioned.

### VJ-BOOT-021 — Evaluate semantic-analysis migration

Only after frontend ownership is stable, measure whether semantic analysis
should move to VJ. Evaluate memory use, compile time, diagnostics quality,
generic/type behavior, incremental analysis, and native integration.

**Acceptance:** a written decision records migrate, retain C++, or split
ownership. A migration candidate must have a semantic differential suite,
type/diagnostic parity, failure-injection tests, and a rollback path. No
semantic migration is accepted solely to increase the percentage of VJ code.

### VJ-BOOT-022 — Evaluate IR/compiler-middle-end migration

Assess normal IR construction, Workflow IR lowering, optimization passes, and
artifact identity separately. Keep LLVM/native emission and runtime ABI stable
while evaluating these layers.

**Acceptance:** each candidate pass has IR serialization, determinism,
performance, VM/native parity, and artifact-digest evidence. Workflow lowering
must preserve operation identity, source spans, child roles, policies, and
versioned ABI fields.

### VJ-BOOT-023 — Define the self-hosted release profile

Create a release profile that clearly states which components are built by
stage0, stage1, stage2, or the system toolchain. Publish bootstrap archives,
checksums, signatures, source revision, dependency manifest, and supported
targets.

**Acceptance:** a release consumer can reproduce the supported compiler from
the published stage0 profile. The release process distinguishes development
bootstrap, contributor stage1, distributable stage2, and optional fixed-point
stage3 verification.

### VJ-BOOT-024 — Add compiler supply-chain and trust checks

Record the provenance of stage0, compiler inputs, standard library artifacts,
native libraries, generated files, and release tools. Verify that a stage does
not silently load a different compiler or package from `PATH`.

**Acceptance:** clean builds fail closed for missing or mismatched inputs;
release evidence contains hashes and tool identities; dependency and generated
artifact policy checks pass before publication.

### VJ-BOOT-025 — Publish the VJ self-hosting developer workflow

Document how a contributor moves from a tagged stage0 release to stage1,
stage2, tests, debugging, and release verification. Provide fast development
commands and slower release commands, as Rust does with separate development
and distribution stages.

**Acceptance:** a new contributor can build the documented stage1 path in a
clean environment, run the differential suite, diagnose a stage mismatch, and
produce the evidence bundle without relying on undocumented local paths.

### VJ-BOOT-026 — Decide the long-term C++/VJ boundary

After at least one successful self-hosted release cycle, decide which C++
components remain permanent infrastructure and which can migrate to VJ. This
decision must consider performance, safety, portability, ABI stability,
debuggability, contributor availability, and bootstrap complexity.

**Acceptance:** the decision records permanent C++ owners, VJ owners,
shared-contract owners, deferred migrations, and explicit reasons. “Rewrite for
purity” is not an acceptance criterion.

### VJ-BOOT-027 — Define the stage component matrix

Split compiler, standard library, bootstrap driver, host tools, runtime bridge,
and target artifacts across stage0, stage1, stage2, and stage3. Record the
build, host, and target triples for every component and identify which stage
owns each output.

Classify every component into a bootstrap tier: stage0-safe, compiler-support,
frontend-dependent, or compiler-private. Also distinguish the
compiler-support runtime needed to build the compiler from the user runtime
needed by applications and Workflow execution.

**Acceptance:** the repository contains a component matrix that distinguishes
compiler, standard library, tools, compiler-support runtime, user runtime, and
packaging. No stage claim is accepted without naming its compiler owner,
standard-library owner, bootstrap tier, host/target triple, ABI, and fallback.

### VJ-BOOT-028 — Implement the bootstrap driver

Create an explicit bootstrap driver that selects stage0, pins source and
dependency revisions, controls build/host/target triples, invokes stage builds,
records compiler identity, runs differential gates, and produces manifests.
The driver may initially be Zig or C++, but it must not depend on the compiler
it is currently building.

**Acceptance:** stage1 and stage2 can be invoked through one explicit driver;
an unexpected `PATH` compiler, source-tree binary, or dependency is rejected.
The driver produces a machine-readable input/output manifest and has a minimal
stage0 fallback path. The driver consumes the component matrix and command
profiles rather than duplicating their rules.

### VJ-BOOT-029 — Freeze deterministic bootstrap libraries

Identify and freeze bootstrap-sensitive libraries and algorithms, including
map ordering, sorting, canonical serialization, compression, hashing,
generated-file ordering, archive metadata, and scheduling-related output.
Keep any required compatibility implementation in the bootstrap source set.

**Acceptance:** repeated stage builds produce the same normalized artifacts;
bootstrap library versions and algorithms are explicit inputs; intentional
algorithm changes fail the fixed-point gate until their evidence and version
policy are updated.

### VJ-BOOT-030 — Freeze the bootstrap language version policy

Define the language and standard-library version that stage0 must support when
compiling bootstrap sources. Specify the minimum stage0 version, syntax and
stdlib compatibility window, feature admission rules, and stage0 rotation
policy.

The policy must have an observable implementation, such as a source version
manifest, compiler flag, or feature gate. It must define how stage0 rejects
newer syntax and how the compiler reports the active language and standard
library versions.

**Acceptance:** a released stage0 can compile the declared bootstrap source
set; unsupported newer syntax fails with a clear diagnostic; raising the
minimum stage0 version requires a documented release decision and migration
evidence.

### VJ-BOOT-031 — Add diverse bootstrap verification

Verify stage builds from more than one trusted bootstrap root and more than one
build environment. Compare a C++ production-root build, a published stage0
archive build, and independent macOS/Linux builds using component, frontend,
IR, manifest, and release-archive evidence.

**Acceptance:** the same source revision produces equivalent stage2 behavior
and normalized release contents from each accepted root. Platform-specific
signatures or linker differences are explicitly isolated; unexplained
differences block promotion.

### VJ-BOOT-032 — Freeze stage command semantics

Define stable commands and output semantics for fast stage1 development,
stage2 release builds, stage3 verification, clean relocation, and diagnostics.
Every produced compiler must report stage, source revision, target, ABI, and
bootstrap compiler identity.

**Acceptance:** fast development commands do not accidentally run release
stages; release commands cannot pass with stage1 only; stage labels are visible
in logs and binaries; missing stage inputs and command misuse fail closed.

### VJ-BOOT-033 — Define compiler performance and resource budgets

Measure and budget compiler build time, source throughput, peak memory,
incremental compilation, formatter throughput, LSP latency, and stage1/stage2
resource deltas against the C++ production baseline.

The benchmark protocol must pin the source revision, host, target, toolchain,
CPU/memory class, cold/warm cache mode, corpus, timeout, and RSS measurement.
The initial budget is a proposal and must be replaced by measured values before
promotion. Until then, use these provisional thresholds: stage1 build time no
more than `2.0x` the C++ baseline, stage2 build time no more than `1.5x` stage1,
and peak RSS no more than `2.0x` the C++ baseline.

**Acceptance:** the repository contains target-specific budgets and a repeatable
benchmark gate for small projects, the VJ compiler repository, and release
builds. A self-hosted stage that passes functionally but exceeds an accepted
budget is not promoted without an explicit decision.

The `VJ-BOOT-027` through `VJ-BOOT-033` tasks are stable task identifiers for
bootstrap hardening. Their execution order follows the dependency graph and
milestone prerequisites rather than numeric order alone.

## 7. Stage dependency graph

```text
001 scope/owners
  ├── 027 component/stage matrix
  ├── 030 language-version policy
  └── 032 command semantics

002 stage0 artifact ── 003 reproducibility evidence
          │                    │
          └──────────┬─────────┘
                     └── 006 ABI subset ── 007 serialized frontend artifacts

004 tool dogfooding ── 005 workflow release orchestration

007 serialized frontend artifacts
                         │
                  008 shadow lexer
                         │
                  009 shadow parser/AST
                         │
                  010 formatter/LSP shadow
                         │
                  011 bootstrap subset ── 012 bootstrap stdlib
                         │                         │
                         └────────────── 013 VJ frontend source
                                                   │
                                             014 vj-bootstrap
                                                   │
                                             015 stage1
                                                   │
                                             016 stage2
                                                   │
                                  017 differential/fixed-point gates
                                                   │
                                             018 clean stage3
                                                   │
                                      019–022 ownership migration decisions
                                                   │
                                      023–025 release and trust
                                                   │
                                      031 diverse verification
                                                   │
                                             026 boundary review

029 deterministic libraries ──┐
030 policy ───────────────────┴── required before bootstrap subset
030 enforcement ───────────────── required by bootstrap source and stage gates
032 policy ────────────────────── required before stage command implementation
032 implementation ────────────── consumed by bootstrap driver and release gates
033 performance budget ─────────── required before ownership promotion
```

The graph is intentionally topological even though the task IDs are not.
Where a task is listed in more than one wave, the stricter prerequisite wins.

## 8. Acceptance gates

Every self-hosting task must use the following gates where applicable.

### Gate A — Source and grammar

- canonical VJ source parses;
- negative source is rejected at the owning phase;
- formatter round-trip is stable;
- source spans and diagnostics are preserved;
- workflow syntax continues to use the native grammar path.

### Gate B — Frontend differential

- C++ and VJ token streams agree;
- AST shape and source locations agree;
- symbol/type summaries agree;
- import and generic resolution agree;
- diagnostics agree after documented normalization.
- at least one independent oracle is used for the bootstrap subset, such as a
  reference interpreter, property-based test, metamorphic test, or grammar
  fuzzing corpus;

### Gate C — Runtime parity

- VM and native results agree;
- failure identity and error payload agree;
- cancellation, timeout, suspension, and retry agree where applicable;
- no host fallback hides a missing native path;
- ownership and cleanup are verified.

### Gate D — Bootstrap purity

- stage1 uses the declared stage0 compiler;
- stage2 uses stage1 for VJ-owned components;
- no accidental `PATH` compiler is used;
- no private source-tree binary is loaded;
- build inputs and generated artifacts are recorded.

### Gate E — Clean relocation

- build works outside the source checkout;
- caches can be empty;
- developer-only tools are absent;
- target-matched native dependencies are explicit;
- artifacts carry source, target, ABI, and stage identity.

### Gate F — Release promotion

- all required platform gates pass;
- stage2 output is tested as a user-facing compiler;
- archive and signature checks pass;
- rollback to the previous C++/stage0 path remains documented;
- no self-hosting claim is made from a partial stage.

### Gate G — Self-hosting promotion

The self-hosting stream may become an active implementation program only when:

- the foundation baseline remains green;
- `WF-LANG-001` through `WF-LANG-006` are complete, or an explicit owner
  decision records a waiver for a non-Workflow bootstrap component;
- the public ABI, standard-library, and release artifact contracts are stable;
- the bootstrap owner and review authority are assigned;
- the selected VJ-owned component and rollback path are recorded;
- the promotion decision distinguishes compiler-support runtime from user
  runtime and does not imply a full runtime rewrite.

## 9. Go/Rust/VJ evolution crosswalk

This crosswalk is a planning control, not a claim that VJ has reached the
corresponding maturity. Each row identifies the historical pattern, the VJ
adaptation, and the evidence required before advancing.

| Evolution concern | Go precedent | Rust precedent | VJ decision and evidence |
| --- | --- | --- | --- |
| First implementation | Early Go compiler/toolchain was written in C and assembler; Go 1.5 moved the compiler and runtime toward Go. | Rust's early compiler was written in OCaml before the modern Rust bootstrap chain. | Keep C++20 as the production root; migrate bounded tools/frontend components first. Require owner map, differential artifacts, and rollback evidence. |
| Bootstrap stages | An earlier Go toolchain builds the new toolchain, which then rebuilds itself. | stage0 builds stage1, and stage1 builds stage2; stage distinctions are explicit. | Stage0 is a published artifact; stage1 and stage2 must be invoked by the explicit driver and report compiler identity. |
| Tool stratification | Go's bootstrap process separates bootstrap tooling from the toolchain being built. | Rust documents stage-specific bootstrap tools and avoids treating every tool as available at every stage. | `VJ-BOOT-027` assigns stage0-safe, compiler-support, frontend-dependent, and compiler-private tiers. |
| Runtime boundary | Go's compiler transition did not require an immediate replacement of every low-level runtime boundary. | Rust bootstrap can build compiler tools while runtime and platform responsibilities remain separately governed. | Separate compiler-support runtime from user runtime; GC, VM, native ABI, and LLVM remain C++ owners until independent migration gates pass. |
| Fixed point | Go rebuild verification compares a rebuilt toolchain with the published toolchain. | Rust stage2 and later bootstrap checks validate that the compiler can rebuild itself. | Require R1 semantic, R2 normalized-artifact, and eligible R3 byte-level evidence; unexplained differences block promotion. |
| Reproducible release | Go's rebuild process records environment and toolchain sensitivity instead of assuming identical output. | Rust's bootstrap process makes stage inputs and tool roles explicit. | `VJ-BOOT-003`, `029`, and `031` record inputs, normalization, roots, host/target triples, and exceptions. |
| Migration policy | Go's historical transition was a deliberate compiler/toolchain conversion, not an all-at-once rewrite. | Rust continues to use staged ownership and separate bootstrap tooling. | Every VJ ownership change requires parity, performance, platform, release, and rollback evidence; stage2 success alone does not migrate semantic, IR, backend, GC, or runtime ownership. |

The primary external references are the [Go 1.5 transition notes](https://go.dev/doc/go1.5),
[Go source bootstrap documentation](https://go.dev/src/cmd/dist/README),
[Go rebuild verification](https://go.dev/rebuild), and the [Rust bootstrap
guide](https://rustc-dev-guide.rust-lang.org/building/bootstrapping/what-bootstrapping-does.html).

### Comparative completion test

VJ is comparable to the relevant Go/Rust bootstrap phase only when the
corresponding evidence exists:

1. `Go-like bootstrap`: a clean, documented stage0 builds the declared VJ
   bootstrap subset through stage1;
2. `Rust-like fixed point`: stage1 builds stage2, stage2 rebuilds the same VJ
   compiler/toolchain, and the differential gate passes;
3. `Release-grade bootstrap`: independent roots and macOS/Linux environments
   produce R1/R2-equivalent outputs, with R3 claims limited to eligible
   artifacts;
4. `Selective self-hosting`: at least one VJ-owned tool or frontend component
   is production-maintained by the VJ path while the C++ fallback remains
   runnable.

No broader self-hosting claim is allowed when only one of these phases passes.

## 10. What must not happen

- Do not rewrite the entire compiler before establishing a shadow differential
  path.
- Do not make the release process depend on a VJ compiler that it is currently
  trying to build.
- Do not replace C++ components because they are large or aesthetically
  uncomfortable.
- Do not use helper-call compatibility paths to make the VJ compiler appear
  self-hosted.
- Do not call a VJ tool self-hosted merely because the current C++ `vj` binary
  can execute it.
- Do not claim stage2 if the VJ-owned source was compiled by stage0 only.
- Do not accept byte-level artifact identity as the only cross-platform proof.
- Do not remove the stage0 fallback until a complete release cycle has passed
  with stage1/stage2 evidence.

## 11. Suggested milestones

### M0 — Dogfood baseline

Complete the selected Wave 0, Wave 1, and Wave 2 tasks for the dogfooding
baseline: `VJ-BOOT-001` through `VJ-BOOT-006`, plus `VJ-BOOT-027`,
`VJ-BOOT-028`, and the policy/implementation slices of `VJ-BOOT-032`. VJ is
used for release and verification tasks, but the compiler remains C++
production code.

### M1 — Shadow frontend

Complete `VJ-BOOT-007` through `VJ-BOOT-010`. VJ has a second frontend and
tooling implementation with differential evidence, but no production ownership
has moved.

### M2 — Bootstrap subset

Complete `VJ-BOOT-011` through `VJ-BOOT-014`, plus `VJ-BOOT-029` and
`VJ-BOOT-030`. A relocatable stage0 toolchain can compile the VJ-owned
bootstrap sources under a frozen deterministic subset.

### M3 — Stage2 compiler

Complete `VJ-BOOT-015` through `VJ-BOOT-018` and `VJ-BOOT-033`. VJ sources can
build the VJ-owned compiler through stage1 and stage2, with fixed-point,
performance, and clean-environment evidence.

### M4 — Self-hosted toolchain release

Complete `VJ-BOOT-019`, `VJ-BOOT-020`, and `VJ-BOOT-023` through
`VJ-BOOT-025`, plus `VJ-BOOT-031`. VJ-owned tools and frontend are
production-maintained, and the release profile is reproducible from diverse
bootstrap roots.

### M5 — Boundary review

Complete `VJ-BOOT-021`, `VJ-BOOT-022`, and `VJ-BOOT-026`. Further migration is
selected by evidence, not by a blanket “rewrite everything in VJ” objective.

## 12. Long-term success definition

VJ self-hosting is successful when a contributor can download a documented
stage0 release, run one command to build stage1, run another to build stage2,
execute the full compiler/toolchain/workflow test matrix, and produce a release
whose behavior is equivalent to the published compiler.

At that point VJ has achieved the important form of language maturity:

> VJ is not only a language implemented by a host language; it is also a
> language that can maintain, test, package, and progressively compile its own
> implementation.
