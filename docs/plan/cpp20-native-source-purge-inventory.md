# C++20 Native Source Purge — B0 Inventory

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> Snapshot date: 2026-08-17  
> Scope: project-owned files only; `src/vendor/**` and `third_party/**` are
> excluded.

## B0 result

The ownership and residue inventory is complete. The initial B0 snapshot
contained one project-owned C implementation; B1-BLD-01 subsequently converted
that source to C++. The inventory and source-map gates remain the authority for
the post-conversion counts.

## Repository counts

| Surface | Count | Interpretation |
|---|---:|---|
| Project-owned headers under `include/` and `src/` | 248 | 201 public `include/vj` headers, 47 internal headers |
| Project-owned `.c` sources | 0 | Converted during B1-BLD-01 |
| Project-owned C++ sources | 1,551 | `src`, tests, benchmarks, and tools |
| Public headers containing `extern "C"` | 174 | Entire public header surface requires API migration |
| Source/header files containing `extern "C"` | 270 | Implementation and internal boundary migration required |
| C++/project headers including `.h`/`.hh` headers | 496 | Includes system, third-party, and project headers; classify before removal |

The counts are inventory measurements, not completion claims. The 174 public
linkage files include headers that may be declaration-only, so each must be
classified by ownership and use before editing.

## Header distribution

| Root | Headers |
|---|---:|
| `include/vj/**` | 201 |
| `include/vj_xxhash.hpp` | 1 |
| `src/debug/**` | 8 |
| `src/module/**` | 2 |
| `src/runtime/**` | 5 |
| `src/semantic/**` | 16 |
| `src/stdlib/**` | 7 |
| `src/utils/**` | 0 |
| `src/vm/**` | 3 |
| `src/workflow/**` | 4 |

## C linkage distribution

| Root | Files containing `extern "C"` |
|---|---:|
| `include/vj/**` | 174 |
| `src/build/**` | 1 |
| `src/codegen/**` | 39 |
| `src/compiler/**` | 1 |
| `src/debug/**` | 14 |
| `src/docgen/**` | 4 |
| `src/format/**` | 1 |
| `src/ir/**` | 11 |
| `src/lexer/**` | 5 |
| `src/main.cpp` | 1 |
| `src/module/**` | 1 |
| `src/package/**` | 2 |
| `src/parser/**` | 25 |
| `src/platform/**` | 1 |
| `src/repl/**` | 7 |
| `src/runtime/**` | 45 |
| `src/semantic/**` | 15 |
| `src/stdlib/**` | 34 |
| `src/tools/**` | 7 |
| `src/utils/**` | 8 |
| `src/vm/**` | 38 |
| `src/workflow/**` | 10 |

## Product-target source map

The canonical product entrypoints are declared in `build/context.zig`; the
shared compiler/runtime closure is assembled in `build/runtime.zig` and
`build/compiler_core.zig`. The migration must update the entrypoint and the
closure together.

| Product target | Canonical entrypoint | Shared closure | Generated or linked artifacts |
|---|---|---|---|
| `vj` | `src/main.cpp` | `vj_core`, workflow, network/debug/profiler backends | installed executable and dynamic backend libraries |
| `vjc` | `src/tools/vjc.cpp` | compiler core frontend, IR, semantic, codegen, runtime | installed compiler executable |
| `vjbuild` | `src/tools/vjbuild.cpp` | compiler core and native build helpers | installed project-builder executable |
| `vjfmt` | `src/tools/vjfmt.cpp` | lexer, parser, formatter, diagnostics | installed formatter executable |
| `vjdoc` | `src/docgen/docgen_main.cpp` | parser, semantic, docgen, runtime | installed documentation generator |
| `vjls` | `src/lsp/vjls_main.cpp` | `vj_core` and language-server support | installed language server |
| `vjpm` | `src/package/vjpm.cpp` | package core, module resolver, filesystem/runtime support | installed package manager |
| test runner | `src/tools/test_runner.cpp` | test runner and compiler/runtime closure | test executable and reports |
| native VJ bundle | `src/runtime/nativeLinkEntry.vj` | native linker, stdlib native object, backend libraries | `lib/libvj_stdlib_native.o` and native executable |

Target-level source lists also exist in `build/tests/*.zig`; they must not
silently select a different language implementation from the product target.
This map is the ownership baseline for B1's source-list drift check.

## Externally consumed symbol and layout inventory

The external-consumer boundary is the public `VJ_API` surface plus the
canonical product entrypoints and their installed artifacts. The current
inventory contains 353 `VJ_API` declarations across these 14 public headers:

```text
include/vj/l5.hpp
include/vj/platform.hpp
include/vj/vj_core_abi.hpp
include/vj/vj_llvm_backend_abi.hpp
include/vj/workflow.hpp
include/vj/workflow_artifact.hpp
include/vj/workflow_compiler.hpp
include/vj/workflow_digest.hpp
include/vj/workflow_durable_runtime.hpp
include/vj/workflow_native.hpp
include/vj/workflow_runtime.hpp
include/vj/workflow_sidecar.hpp
include/vj/workflow_state_store.hpp
include/vj/workflow_vm.hpp
```

The externally consumed layouts are the opaque handles and public result
records declared by those headers: runtime, workflow, snapshot, artifact,
backend, platform, and ABI result types. Their ownership/destruction
contracts are migration blockers and must be converted together with the
declaring API; no implementation batch may change their size, field order, or
allocator ownership accidentally. The product source map above records the
native entrypoints and installed consumers that must be revalidated after each
public-boundary batch.

The inventory command for refreshing this boundary is:

```text
rg -l 'VJ_API' include/vj -g '*.h'
rg -n 'VJ_API|typedef struct|struct Vj|typedef enum' include/vj -g '*.h'
```

## Opaque-pointer, callback, and function-table ownership inventory

The current ownership rules are grouped by boundary contract:

- **Created opaque handles:** `create`/`open` functions return caller-owned
  runtime, workflow, artifact, snapshot, state-store, debugger, and L5
  handles. The matching `destroy`/`close`/`release` function is the sole
  public destruction path.
- **Borrowed views:** `const` pointers returned from identity, result, active
  artifact, and inspection functions remain owned by the originating handle.
  Callers must not free or retain them past the documented owner lifetime.
- **Callbacks and context pointers:** callback function pointers and `void*`
  context values are borrowed. The registering caller owns the context and
  guarantees its lifetime through callback execution; the callee does not
  destroy it.
- **Function tables/configuration:** callback tables such as workflow host
  callbacks and backend hooks are borrowed configuration objects. The
  registered owner must outlive the runtime or subscription that invokes them.
- **Internal `void*` fields:** semantic/module symbol-table pointers,
  allocator-private data, LLVM handles, and secure allocation pointers are
  implementation-owned boundary adapters. They require module-local typed
  replacements during B2-B8 and must not be reinterpreted as transferable
  ownership.

Destruction and callback names were cross-checked against the public headers,
including `*_destroy`, `*_close`, `*_release`, `*_free`, callback typedefs, and
`void*` context fields. This inventory is a migration contract, not permission
to preserve the C ABI.

## B0 debug build and full-test baseline

The first authoritative local baseline was rerun after the inventory updates:

```text
zig build: PASS
zig build test: FAIL
test graph: 310/344 steps succeeded
test graph failures: 20
test summary executable: 25 passed, 0 failed
```

The full test graph reached completion and recorded failures without changing
implementation sources. The first observed contract failure was vjfmt grammar
coverage reporting unclassified native workflow controls:
`AST_WORKFLOW_CONTROL_AWAIT_EVENT`, `AST_WORKFLOW_CONTROL_DELAY`, and
`AST_WORKFLOW_CONTROL_TIMER`. Other failures included dependent native test
compilation and three Python-backed gates. This is the B0 baseline evidence;
it is not being treated as a C++20 purge regression.

The VM/native parity baseline was then run with the artifact-root environment
required by its runner:

```text
VJ_ARTIFACT_ROOT=<debug artifact root> zig build test-vj-vm-native-parity: PASS
fixtures compared: 20
result: VM/native parity passed for all fixtures
```

The first invocation without `VJ_ARTIFACT_ROOT` failed before fixture
execution because the runner requires that environment variable. The retry
used the build-produced debug artifact root and passed all 20 fixtures.

## Sanitizer and benchmark baseline

The debug AddressSanitizer build completed successfully:

```text
zig build -Dasan=true: PASS
target: host macOS arm64, Debug-llvm-dynamic-asan
```

The benchmark suite produced measurements for the targets that compiled, but
the aggregate command failed because several benchmark targets have unresolved
`vj_runtime_resolve_library_path(...)` references from
`network_backend_loader.o`. The recorded build summary was:

```text
zig build bench: FAIL
build summary: 26/40 steps succeeded, 6 failed
```

The normal debug build emitted no compiler diagnostics in its captured output.
These results are the baseline record; no source implementation was changed to
make the sanitizer or benchmark gates appear clean.

## B0 unrelated-work freeze

From this B0 baseline point until B2 begins, the active work scope is frozen
to the native-source purge, its documented blockers, and required baseline
maintenance. Unrelated feature changes are out of scope and require an
explicit exception recorded in the matrix before they are started. This
prevents the baseline and later migration evidence from being contaminated by
independent product changes.

## Cross-platform acceptance baseline status

The repository acceptance definitions were inspected in
`.github/workflows/ci.yml`. The Ubuntu and macOS `build-and-test` job is
currently disabled by `if: ${{ false }}`, and the LLVM acceptance job is
disabled the same way. Therefore the local macOS debug build and parity
results above do not satisfy the Linux/macOS acceptance-job requirement.
`B0-BASE-03` remains open until those jobs are enabled and a hosted Linux run
is available; no cross-platform pass is claimed.

## Generated-file ownership map

| Artifact | Owner | Produced by | Migration rule |
|---|---|---|---|
| Isolated install prefix | build system | `artifact_layout.zig` | Never hand-edit; source changes belong in build graph |
| `lib/libvj_stdlib_native.o` | runtime/native pipeline | `build_stdlib_native_step` in `runtime.zig` | Regenerate after native-source changes |
| `libvj_core`, `libvj_network_backend`, debug/profiler libraries | runtime build graph | `runtime.zig` | Treat as build outputs, not source inventory |
| target vendor archives | release vendor preparation | `build_vendor_archives.sh` | Never rename third-party objects during project purge |
| generated workflow/native reports | workflow test gates | workflow scripts and test steps | Update generator or fixture owner, not output |
| Zig cache and `zig-out/**` | Zig/build runner | Zig build | Excluded from project-source migration |

No generated project-owned header was found in the current source inventory.
Generated artifacts remain excluded from rename operations and are verified by
their owning build step.

## Ownership classification

### Project-owned and in scope

- `include/vj/**`
- `include/vj_xxhash.hpp`
- `src/{build,codegen,compiler,debug,docgen,format,ir,lexer,module,package,parser,platform,repl,runtime,semantic,stdlib,tools,utils,vm,workflow}/**`
- project-owned files in `tests/`, `benchmarks/`, and `tools/`
- Zig build source lists and quality gates that refer to the above

### External and out of scope

- `src/vendor/**`
- `third_party/**`
- system headers such as `<unistd.h>`, `<windows.h>`, and platform SDK
  declarations
- third-party C/C++ headers included to call vendored libraries

### Requires local boundary review

- LLVM, WASM, dynamic loader, and OS integration declarations
- libuv/uWebSockets C-facing vendor calls
- xxHash and compression implementation boundaries
- generated or machine-produced headers

These boundaries may retain the external ABI needed to call the dependency,
but no VJ project-owned C API may re-export them.

## Module priority from B0 evidence

| Priority | Module | Evidence | First batch |
|---:|---|---|---|
| 1 | `utils` | Low-level shared headers; file-extension migration started | B2 |
| 2 | `runtime` | Highest internal linkage count after public headers | B3 |
| 3 | `lexer` / `parser` | Frontend consumers have broad header fan-out | B4 |
| 4 | `semantic` / `ir` | Type and ownership contracts depend on frontend | B5 |
| 5 | `codegen` | 39 linkage-bearing files and backend boundaries | B6 |
| 6 | `vm` / `stdlib` | Runtime behavior and native parity risk | B7 |
| 7 | tools and product surfaces | Hidden source-list dependencies must be audited last | B8 |
| 8 | public headers | Breaking API rename and C API deletion | B9 |

## B0 evidence commands

The following inventory commands were run from the repository root:

```text
rg --files include src -g '*.{h,hpp}' -g '!src/vendor/**' -g '!third_party/**'
rg --files src tests benchmarks tools -g '*.c' -g '!src/vendor/**' -g '!third_party/**'
rg -l 'extern\s+"C"' include src -g '*.{h,hpp,cpp,cc,cxx}' -g '!src/vendor/**' -g '!third_party/**'
rg -l '#include\s*[<"][^">]+\.(h|hh)[">]' src include
```

The C++20 build and RE2-enabled regex test were already verified in commit
`266698427`. The current B1-BLD-01 conversion changed only the xxHash adapter
extension and its build source entry; the source-map and debug build were
rerun afterward.

## B1 first gate implementation

The first B1 policy check is now present at
`scripts/checks/general/check_cpp20_native_source_policy.py`.

- inventory mode reports the current project-owned source count and residue;
- strict mode fails on any project-owned `.h`, `.hh`, `.c`, or `extern "C"`;
- strict mode also fails on C standard-library `.h` includes from project C++
  and `.hpp` files;
- vendor, third-party, generated-output, and Zig-cache paths are excluded;
- the strict failure is intentional at this stage because the migration debt
  has not yet been removed.
- the inventory-mode checker is wired into `zig build test` and is also
  available as `zig build check-cpp20-source-policy`; neither build step uses
  strict mode before B10.

Observed gate result:

```text
project_source_count=522
forbidden_c_extension_count=212
extern_c_file_count=444
c_standard_header_include_count=204
inventory_mode=status=OK
strict_mode=status=FAILED (expected pre-migration)
```

The second B1 check is now present at
`scripts/checks/general/check_cpp20_product_source_map.py`.

- all seven canonical product entrypoints exist;
- all seven checker entrypoints match the canonical declarations in
  `build/context.zig` (`canonical_entrypoint_mismatch_count=0`);
- 236 build source references resolve to existing project or vendored files;
- all 236 references use `.cc`, `.cpp`, `.cxx`, or `.hpp`;
- no existing project-owned C reference remains after converting
  `src/utils/vj_xxhash_impl.c` to `src/utils/vj_xxhash_impl.cpp`;
- relative C files used by nested third-party build directories are ignored
  unless they resolve to a project-owned repository path.
- the source-map checker is wired into `zig build test` and is also available
  as `zig build check-cpp20-source-map`; its strict failure remains deferred
  until the referenced C implementation is migrated.

Observed source-map result:

```text
entrypoint_count=7
missing_entrypoint_count=0
canonical_entrypoint_count=7
canonical_entrypoint_mismatch_count=0
project_source_reference_count=236
project_cpp_reference_count=236
project_non_cpp_reference_count=0
project_c_reference_count=0
strict_mode=status=OK for source-list C-reference scope
```

The two inventory gates now execute as part of the repository build graph
before aggregate tests. This closes the first B1 workflow integration without
pretending that the known migration debt is already clean.

The B1 build-mode inspection found no active project C/C++ migration switch in
`build/options.zig`, `build.zig`, or the build modules. The remaining
`-std=c11`/`-std=c99` flags are attached to vendored C implementations such as
mbedTLS, zstd, and platform vendor sources; they are retained as external
boundary settings and are not legacy project-mode consumers.

## B2 file-extension migration

- `B2-FILE-01`: Renamed the sole project-owned utility header
  `src/utils/vj_alloc.h` → `src/utils/vj_alloc.hpp`. Updated include guards,
  150+ source/test/benchmark/build references, and active documentation
  mentions. `src/platform/` had no project-owned `.h` files.
- `B2-FILE-02`: Already satisfied by `src/utils/vj_xxhash_impl.c` → `.cpp`
  during B1-BLD-01; no project-owned utility `.c` sources remain.

Verification:

```text
zig build → PASS (2026-08-18, macOS aarch64 debug)
check_cpp20_native_source_policy.py → inventory OK, forbidden_c_extension_count=212
check_cpp20_product_source_map.py → 236/236 C++ refs, 0 C refs
```

### B2-API-01 utility struct names

Replaced anonymous utility/platform struct typedefs with named tags (ABI layout
unchanged): `Buffer`, `Arena`, `Vector`, `HashTable`, `VJDebugConfig`,
`VJBenchResult`, `VJProfileEntry`, `VJProfileScope`, `VJProfileGuard`,
`VjPlatformInfo`, and internal benchmark sample/baseline structs.

```text
zig build → PASS (2026-08-18)
```

### B2-API-02 typed utility containers

Replaced anonymous `*Impl` structs with named C++ container classes backed by
`std::vector`, `std::unordered_map`, or `std::string` (Abseil when enabled):

- `PointerVector` for `Vector`
- `StringPointerMap` for `HashTable`
- `StringBuffer` for `Buffer`

Opaque class declarations and `*_storage()` accessors live in
`include/vj/utils/{vector,hashtable,buffer}.hpp`; implementations stay in the
matching `.cpp` files to preserve placement-new layout and avoid pulling Abseil
into public headers.

```text
zig build → PASS (2026-08-18)
```

### B2-MEM-01 utility ownership contract

Defined explicit ownership for the four B2 utility containers:

| Container | Handle | Elements / views |
|---|---|---|
| `Buffer` | caller-owned; `buffer_destroy` required | `buffer_cstr` borrowed; `buffer_to_string` transfers heap copy |
| `Vector` | caller-owned | stored `void*` are non-owning |
| `HashTable` | caller-owned | keys copied into table; values non-owning |
| `Arena` | caller-owned | bump pointers borrowed until reset/destroy |

Authoritative C++ policy types live in `include/vj/utils/ownership.hpp`; the
public C headers carry matching B2-MEM-01 comment blocks.

```text
zig build → PASS (2026-08-18)
```

### B2-MEM-02 RAII guards

Added utility and platform RAII helpers and wired file/heap guards into active
utility/platform code paths:

- `include/vj/utils/raii_guards.hpp`: `FileHandle`, `HeapUnique`, `HeapCStr`,
  `BufferGuard`, `VectorGuard`, `HashTableGuard` (complements existing
  `include/vj/arena_guard.hpp`)
- `include/vj/platform_guard.hpp`: `MutexLockGuard`, `DylibGuard`, `SocketGuard`
- Adopted `FileHandle`/`HeapCStr` in `debug.cpp`, benchmark baseline I/O,
  profiler report export, and Linux RSS probing in `platform.cpp`

```text
zig build → PASS (2026-08-18)
```

### B2-MEM-03 arena and GC lifetime boundary

Documented the non-interchangeable utility memory domains and preserved arena
semantics during migration:

| Domain | API | Lifetime |
|---|---|---|
| Arena bump | `arena_alloc*` | borrowed until `arena_reset` / destroy |
| Utility heap | `vj_heap_*` | owns arena backing blocks and utility containers |
| Runtime tracked | `vj/memory.hpp` | deferred to B3 |
| GC managed | `gc.h` | VM objects only; utility layer must not allocate/adopt |

Authoritative C++ contract: `include/vj/utils/arena_lifetime.hpp`.

```text
zig build → PASS (2026-08-18)
```

### B2-ABI-01 benchmark C ABI isolation (partial)

Moved the benchmark implementation out of `extern "C"` into `namespace vj::utils`
and added `src/utils/benchmark_interop.cpp` as the sole C export surface for
benchmark APIs. Build graphs that already compiled `benchmark.cpp` now also
compile `benchmark_interop.cpp`.

### B2-ABI-01 platform C ABI isolation (complete)

Moved platform implementation into `namespace vj::utils` with `*_impl` hooks in
`include/vj/utils/platform_impl.hpp`. Added `src/platform/platform_interop.cpp`
as the sole C export surface; wired through `addCompilerCorePlatform`,
`addCompilerCorePlatformWithoutFilesystem`, debug utils bundle, and cpp20 smoke
targets. System headers stay outside the namespace to preserve POSIX type lookup.

This closes B2-ABI-01 for utility/platform owners (`benchmark`, `profiler`,
`vj_logger`, `platform`).

```text
zig build → PASS (2026-08-18)
```

### B2-ABI-01 vj_logger C ABI isolation (partial)

Moved unified logger facade into `namespace vj::utils` with `*_impl` hooks in
`include/vj/utils/vj_logger_impl.hpp`. Added `src/utils/vj_logger_interop.cpp`
as the sole C export surface; wired through `runtime.zig` and the fallback test
target. `zig build test-vj-logger-fallback` PASS.

```text
zig build → PASS (2026-08-18)
```

### B2-BLD-01 build/install reference convergence (complete)

Centralized migrated utility build wiring in `build/compiler_core.zig`:

- `addCompilerCoreBenchmark` → `benchmark.cpp` + `benchmark_interop.cpp`
- `addCompilerCoreVjLogger` → `vj_logger.cpp` + `vj_logger_interop.cpp`
- `addCompilerCoreXxhashImpl` → `vj_xxhash_impl.cpp`

Updated `build/benchmarks.zig`, `build/runtime.zig`,
`build/tests/module_stdlib_tools.zig`, and
`build/tests/midend_backend_runtime.zig` to use the helpers and remove stale
`.c` references. Removed duplicate `benchmark_interop.cpp` compile on
`bench_lexer_exe`.

```text
zig build → PASS (2026-08-18)
check_cpp20_product_source_map.py → project_cpp_reference_count=240, project_c_reference_count=0
```

### B2-TEST-01 utility verification (complete)

Focused utility/platform verification on macOS aarch64:

| Step | Result |
|------|--------|
| `zig build test-utils` | PASS (vector 8, hashtable 8, buffer 8, arena 6, debug 11, profiler 19) |
| `zig build test-platform` | PASS (32/32) |
| `zig build test-xxhash` | PASS (5/5) |
| `zig build test-vj-logger-fallback` | PASS (2/2) |
| `zig build test-utils -Dasan=true -Dubsan=true` | PASS |
| `zig build test-platform -Dasan=true -Dubsan=true` | PASS |
| `zig build test-vj-logger-fallback -Dasan=true -Dubsan=true` | PASS |

Build fix: `addCompilerCorePlatform` and debug utils wiring now add `src` +
`src/utils` include paths so RAII/platform tests compile against
`vj_alloc.hpp`.

```text
zig build test-utils/test-platform/test-xxhash/test-vj-logger-fallback → PASS (2026-08-18)
sanitizer reruns → PASS (2026-08-18)
```

### B2-TEST-02 compiler smoke verification (complete)

C++20 compiler smoke targets that exercise migrated utility/platform code:

| Step | Result |
|------|--------|
| `zig build test-cpp20-semantic` | PASS (45/45) |
| `zig build test-cpp20-vm` | PASS (175/175) |
| `zig build test-cpp20-ir` | PASS (173/173) |
| `zig build test-cpp20-test-framework` | PASS (5/5) |
| `zig build test-cpp20-runtime` | PASS (120/120) |

Build fixes in `build/tests/cpp20.zig`: use `addCompilerCorePlatform` instead of
manual platform source lists; link `runtime_layout.cpp` for runtime smoke.

**B2 batch exit:** utility/platform owners compile C++20-only with interop
bridges; product source-map reports zero project-owned C build references.

```text
B2 smoke suite → PASS (2026-08-18)
```

### B3-FILE-01 runtime header renames (complete)

Renamed all project-owned runtime headers under `src/runtime/` to `.hpp`:

- `runtime_layout.hpp`
- `optional_backend_integrity.hpp`
- `fs_error_contract.hpp`
- `vj_regex_engine_alias.hpp`
- `vj_native_runtime.hpp`

No project-owned `.h` files remain under `src/runtime/`.

```text
zig build → PASS (2026-08-18)
```

### B3-FILE-02 runtime implementation extensions (complete)

Verified all project-owned runtime implementations under `src/runtime/` are
already `.cpp`; no build target references `src/runtime/*.c`.

```text
inventory scan → no src/runtime/*.c in build graphs (2026-08-18)
```

### B3-TYPE-01 internal struct typedef cleanup (partial)

Replaced C-style `typedef struct { ... } Name` with named C++ structs in
translation-unit-local runtime owners:

- `hot_reload.cpp`: `WatchedPath`
- `memory.cpp`: `PoolBlock`, `ArenaChunk`, `InternEntry`
- `str_compress.cpp`: `VjDedupEntry`
- `concurrency.cpp`: `InternalMutex`

ABI-facing tagged layouts in `vj_native_runtime.cpp` (`VjValueTag`, `VjObjType`,
`VjObj`, ...) remain unchanged pending B3-ABI-01.

```text
zig build → PASS (2026-08-18)
```

### B2-ABI-01 profiler C ABI isolation (partial)

Moved profiler implementation into `namespace vj::utils` with `*_impl` hooks
declared in `include/vj/utils/profiler.hpp`. Added `src/utils/profiler_interop.cpp`
as the sole C export surface; wired through `addCompilerCoreProfiler` in
`build/compiler_core.zig`.

```text
zig build → PASS (2026-08-18)
```

## B0 checklist

- [x] `B0-OWN-01` Project-owned source paths enumerated.
- [x] `B0-OWN-02` Vendor and third-party paths excluded.
- [x] `B0-OWN-03` Generated artifacts and generated-header ownership recorded;
  no generated project-owned header was found, and generated outputs are
  assigned to their build or test generators.
- [x] `B0-OWN-04` Project-owned linkage and C-header residue recorded.
- [x] `B0-DEP-04` Public `VJ_API` symbols, externally consumed opaque/result
  layouts, product entrypoints, and installed artifact consumers recorded.
- [x] `B0-DEP-05` Opaque handles, callback/function-table lifetimes, and
  `void*` ownership/destruction rules recorded.
- [x] `B0-DEP-01` Module-level header and linkage distribution recorded.
- [x] `B0-OWN-05` Product-target entrypoints and generated artifact owners recorded.
- [x] `B0-DEP-02` Product-target source map recorded; B1 must implement drift checking.
- [x] `B0-DEP-03` Shared C/C++ header surface identified as migration debt.
- [x] `B0-DEP-04` External ABI boundary categories identified.
- [x] `B0-BASE-01` Debug build and full-test baseline rerun:
  `zig build` passed; `zig build test` completed with 310/344 steps
  succeeding and 20 failures, documented above.
- [x] `B0-BASE-02` VM/native parity rerun with the debug artifact root;
  all 20 parity fixtures passed.
- [ ] `B0-BASE-03` macOS/Linux acceptance jobs remain unverified because the
  corresponding CI jobs are disabled; see the cross-platform status above.
- [x] `B0-BASE-04` Debug compiler output, ASAN result, and benchmark baseline
  were captured; ASAN passed and the benchmark linker failures are documented
  above.
- [x] `B0-BASE-05` Unrelated feature work is frozen until B2; only purge,
  blocker-resolution, and baseline-maintenance changes are allowed.

## B0 exit decision

B0 inventory is complete. B1 is now the next batch and must implement the
repository-wide forbidden-pattern checks and source-list drift check before any
`.h`/`.c` rename or `extern "C"` deletion begins. Linux acceptance remains a
cross-platform B1 verification item.
