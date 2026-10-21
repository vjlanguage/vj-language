# Native translation-unit dependency ownership

## Cold opaque-archive ordering correction — 2026-10-19

A resumed ordinary Fast install/product/database build from empty shared caches
failed before native archive input hashing: libsodium and AsmJit archives did not
yet exist. The producer steps were attached to the configured recipe and forwarded
to translation-unit compilation, but the native opaque-archive normalization
steps consumed raw paths without those prerequisites. Warm products hid the graph
defect. The failed acquisition was explicitly retired before editing; its logs
and source snapshot remain in `packed-dependency-resume-20261019T021317Z`.

The installed Zig 0.16 `Build.LazyPath.addStepDependencies` implementation adds
producer edges for generated paths only; `cwd_relative` inputs add none. Its
`Step.Run.addFileArg` tracks bytes but cannot infer a raw path's producer. Thus a
pre-build or retry after side effects would hide, rather than repair, ownership.
Changing every dependency prefix into an unrelated Run output is unnecessary.

Forward each configured recipe's non-linked-Compile prerequisites through one
shared helper to its native TU, opaque-archive and final-link consumers. Recursive
library traversal carries its own configured recipe. Linked Compile prerequisites
remain excluded because the native archive owner replaces that compilation.
Steps and recipes live for the build invocation; normal DAG ordering handles
concurrency and producer failure. No new runtime, cache, selector or fallback is
introduced. Failed producers prevent downstream input hashing/publication.

Acceptance requires the actual cold missing-input condition, full ordinary builds
and registered product/database tests. Retain successful/failed outputs and exact
identities; a warm retry alone does not prove this repair. Placement is the build
graph owner; backend/automation binaries become reproducible from a clean checkout,
and agents can trust first-build verification. Complexity is one shared edge
forwarder and recipe-aware traversal; runtime/performance improvement is unknown.

Status: design recorded before implementation. Scope: the maintained macOS native
product and component executable build boundary, including its source-owned static
libraries. Other target qualification remains open; no runtime/semantic choice is
changed by this build repair.

## Baseline and root

The retained two-translation-unit experiment in the preceding promotion cohort
returns 11 cold, 12 after a main-only edit, then incorrectly 12 after a body-header
edit that requires 30. A fresh build of the same final source returns 30. Retained
outer manifests include the body header cold, lose it when the other translation
unit rebuilds while body is cached, and restore it with a fresh cache. Ordinary
product builds exhibit the same missing header changes. Source/binary receipts
alone therefore cannot establish that a binary reflects the declared source.

The failure is at the C/C++ compilation/outer-archive dependency boundary. Replacing
linker flags, deleting caches or touching source cannot repair that ownership.

## Compared designs

A qualified patched Zig compiler could import every C object's dependency manifest
on every outer cache path. That requires building, pinning and qualifying a separate
compiler distribution. Keeping one-TU Zig compilations still relies on the affected
outer/inner cache propagation and does not by itself establish dependency closure.
Global header hashes or forced rebuilds discard normal dependency ownership/reuse.

Select normal native compiler translation-unit commands with compiler-emitted
make-style dependency files. [Clang's reference](https://clang.llvm.org/docs/ClangCommandLineReference.html#dependency-file-generation)
defines -MD/-MF including system headers. The installed Zig Build Run API supports
addDepFileOutputArg and imports the depfile into its command cache. Use that graph
facility with actual object inputs to archive/link commands. No manual version
macro, new runtime selector, benchmark branch or permanent fresh-cache path is added.

## Boundaries and invariants

- SDK compiler, SDK, target architecture/deployment minimum, source language,
  per-source flags, owning-module macros and ordered classified includes define
  each compilation. C sources stay C; C++ sources stay C++.
- Preserve optimization/assertion policy: Debug O0 with debug info; Fast O3 and
  NDEBUG; Safe O2 with assertions and fortification; Small Oz and NDEBUG. These
  native compiler settings constitute a new build generation requiring fresh
  qualification; old binary/performance identities become historical.
- Preserve explicit PIC, frame pointer, red zone, stack protection, builtin,
  unwind and code-model settings. Preserve sanitizer ownership and per-source
  overrides. Reject unsupported recipe forms instead of silently dropping them.
- Every translation unit owns an object and -MD depfile. Source/compiler identity
  and generated include producers are graph dependencies; header changes invalidate
  only dependent translation units. SDK system headers are tracked by depfiles,
  alongside the existing authenticated SDK/link-stub identity.
- Native archives contain their module's own objects. Source-owned linked static
  libraries use the same compiler boundary recursively and remain separate
  libraries in link order. Opaque external archives retain their existing producer
  and file identity. Do not force-load every dependency or revive unused owners.
- Keep the configured source recipes as build configuration, but remove the Zig
  multi-TU archive compilation from this ordinary macOS boundary. Do not build an
  unused old archive alongside the native replacement. Generated noncompile
  dependencies remain ordered before consumers.
- Build graph objects live for the build invocation. Per-library outputs are
  memoized in the shared toolchain context. Independent translation units may
  compile concurrently; archive/link depend on terminal successful object outputs.
  Depfiles and objects publish together through the Run output protocol.
- Missing tools, malformed/unsupported recipes, compilation failures and invalid
  dependency files fail the build. There is no fallback to the stale owner. The
  existing guarded process ownership, cancellation and retirement protocol remains.

## Migration and acceptance

First qualify the same partial-rebuild/header-change counterexample through the
actual new host compilation function. Cover nested/private/shared/system/generated
headers, C/C++, source-owned dependency libraries, include precedence, flags and
configuration changes, and unchanged-build identity/reuse. Retain raw commands,
outputs and dependencies. A minimal correctness experiment is not a performance
benchmark and contributes no runtime score.

Then build the ordinary product and maintained Fast/Safe product/database/GC/
scheduler/diagnostic gates; repeat six ordinary source/program/AOT promotion probes,
ten source-authority checks, and fresh three-lane Express/Blog correctness. Confirm
source/input stability and current binary identities. Unsupported sanitizer and
cross-target qualification stays unproven rather than bypassing existing guards.

Placement is build compilation/dependency ownership. Backend and automation users
benefit from binaries reflecting edits; agents can trust incremental repair evidence.
Complexity adds an explicit per-TU compilation recipe and shared library-output map,
while removing the affected aggregate compiler owner from the macOS product path.
No startup/runtime gain is estimated. Research counts as progress only after the
selected boundary is implemented and verified.


## Review refinements before qualification

Resolve default C sanitizer policy explicitly: Debug full undefined checks, Safe
undefined traps, Fast/Small off. Full mode retains undefined checks alongside any
requested address/thread instrumentation, and full-mode objects require the matching
link runtime. Source overrides remain last. The unqualified nonstatic-core macOS
option is rejected rather than entering a producer-backed old aggregate through
library search paths. Dynamic-core configuration remains unqualified; this is not
a claim that all former build options have been migrated.

Depfiles cover opened headers but not absent candidates. Qualification must include
creating a new higher-priority header and a formerly absent __has_include target.
A separate filename namespace inventory for declared include/source directories and
SDK/compiler includes will invalidate lookup decisions on additions/removals/renames;
header content remains owned by each compiler depfile. This is not a global header
content hash or a substitute for the per-TU compilation repair. Generated directory
outputs retain their producer identity. Undeclared external include namespaces need
explicit qualification; no unrestricted negative-lookup guarantee is inferred.

## Review refinements before final acquisition

Per-source flags may not introduce untracked include roots, driver configuration,
response files, or preprocessor forwarding. Such recipes fail explicitly and must
express lookup paths through the module's declared include directories. The native
full undefined-behavior mode excludes vptr and function checks, preserving the
selected build's supported check contract rather than silently strengthening it.

The maintained acquisition has eighteen fixed cases. Unrun cases remain unknown.
Selective recompilation compares all object paths, including metadata changes at
existing paths and removals, and retains before/after metadata and each executable.
Six unit tests exercise false selective-rebuild credit and namespace invalidation
for missing names, content-only edits, symlink traversal, retargeting, and cycles.
These tests validate the oracle; they do not establish product build acceptance.

The first complete-oracle acquisition stopped at generated-header granularity:
semantic exit43 was correct, but all three root translation units recompiled.
The generated directory is a content-addressed producer output; changing its
contents changes the include-directory argument for every unit that declares it.
Qualification therefore expects those three recipe changes, while private, nested,
shared, system and library header content edits retain selective dependency checks.
This is a documented conservative rebuild cost, not a stale-code failure. The
failed acquisition remains retained. Stable generated-directory indirection is
not introduced to manufacture a more selective result.

Ordinary network-library installation now consumes the same memoized native
archive as executable linking. It no longer attaches the obsolete aggregate
compiler to the macOS install graph. Other target configurations retain their
existing producer and remain outside this native-macOS qualification.

## Actual-product SDK ordering correction

The first ordinary install/regression acquisition fails compilation: the former
Zig SDK helper inserts SDK/usr/include as an explicit system include before the
native driver's libc++ directories. libc++ then rejects math.h/stddef.h ordering.
The owning correction removes that obsolete helper and its SDK path injections
from native runtime recipes. The native driver owns standard headers, frameworks,
and system library searches through the explicitly authenticated -isysroot SDK.
Project and declared dependency includes remain explicit. No standard header shim
or per-source workaround is added. Acceptance requires the ordinary full product
and Fast/Safe regressions; the eighteen-case dependency fixture alone is insufficient.
