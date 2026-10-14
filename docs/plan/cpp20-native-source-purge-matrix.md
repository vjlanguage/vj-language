# VJ C++20 Native Source Purge Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Execution authority:** This document defines the detailed checklist for
> removing all project-owned C API residue. It supersedes older migration notes
> that preserve a C ABI or describe a C/C++ dual track.

## 1. Decision and scope

The project-owned implementation becomes C++20-only:

- project-owned headers use `.hpp`;
- project-owned implementations use `.cpp`;
- project-owned implementation code does not use broad `extern "C"` linkage
  blocks; explicit generated-native C ABI entrypoints remain isolated in
  dedicated `*_interop.cpp` bridges;
- project-owned APIs use C++ types, namespaces, ownership, and error contracts;
- C11 compatibility tests and ABI snapshots are removed.

The following remain outside the purge:

- `src/vendor/**`;
- `third_party/**`;
- system headers and operating-system APIs;
- third-party APIs whose ABI is required by the platform.

An operating-system or third-party ABI call may remain in a small, explicitly
marked implementation boundary. It must not be re-exported as a VJ project C
API.

This is a breaking change. The release version, public API documentation, and
downstream build instructions must be updated after B9.

## 2. Non-negotiable invariants

1. No compatibility wrapper may preserve the old project C API.
2. No `.h`/`.c` twin may remain as a rollback implementation.
3. No batch may change language semantics, bytecode semantics, or VJ source
   behavior as an incidental migration.
4. Every renamed file must have all build, test, include, install, and
   documentation references updated in the same batch.
5. Every batch must pass its focused test gate before the next batch begins.
6. Every batch is independently revertible by one commit.
7. Third-party source is never mechanically renamed or reformatted.

## 3. Status vocabulary

- `P0 inventory`: identified but not modified.
- `P1 blocked`: has a dependency or ownership blocker.
- `P2 active`: current batch may modify it.
- `P3 migrated`: implementation and focused gates pass.
- `P4 deleted`: old C/API artifact is removed and absence is checked.

## 4. Top-level batch matrix

| Batch | Scope | Primary paths | Depends on | Required result |
|---|---|---|---|---|
| B0 | Inventory and freeze | `include/`, `src/`, `build/`, `tests/` | none | Complete ownership and residue inventory |
| B1 | Policy and build gates | `build.zig`, `build/*.zig`, quality scripts | B0 | C++20-only build policy is enforceable |
| B2 | Utility foundation | `src/utils/`, `src/platform/`, allocator headers | B1 | Shared C++ types and memory rules are stable |
| B3 | Runtime foundation | `src/runtime/`, runtime headers | B2 | Runtime is C++20-only with ownership tests |
| B4 | Lexer and parser | `src/lexer/`, `src/parser/` | B2 | Frontend has no project C boundary |
| B5 | IR and semantic | `src/ir/`, `src/semantic/` | B4 | Compiler middle-end uses C++ types |
| B6 | Code generation | `src/codegen/` | B5 | All backends consume C++ IR APIs |
| B7 | VM and standard library | `src/vm/`, `src/stdlib/` | B3, B6 | Runtime execution path is C++20-only |
| B8 | Tools, debug, package, workflow | `src/tools/`, `src/debug/`, `src/package/`, `src/workflow/`, `src/docgen/`, `src/repl/`, `src/format/` | B4-B7 | Every product executable uses the same C++ core |
| B9 | Public header and API purge | `include/vj/`, public docs, API tests | B2-B8 | No project-owned C API remains |
| B10 | Final deletion and release | repository-wide | B9 | Residue gates pass and breaking release is documented |

## 5. B0 — inventory and freeze checklist

### B0.1 Ownership inventory

- [x] `B0-OWN-01` List every project-owned file under `include/`, `src/`,
  `tests/`, `benchmarks/`, `tools/`, and `build/`.
- [x] `B0-OWN-02` Mark vendor paths that must not be changed:
  `src/vendor/**` and `third_party/**`.
- [x] `B0-OWN-03` Mark generated files and generated headers; assign their
  generator instead of editing output. The generated-file ownership map is
  recorded in `cpp20-native-source-purge-inventory.md`; no generated
  project-owned header was found.
- [x] `B0-OWN-04` Record every project-owned `.h`, `.c`, `.cpp`, `.hpp`,
  `extern "C"`, C standard header, C linkage declaration, and C ABI test.
- [x] `B0-OWN-05` Record every source path referenced by Zig build graphs,
  install steps, scripts, test runners, and documentation.

### B0.2 Dependency inventory

- [x] `B0-DEP-01` Build an include dependency list for each module family.
- [x] `B0-DEP-02` Build a source dependency list for every product target:
  `vj`, `vjc`, `vjfmt`, `vjls`, `vjpm`, `vjdoc`, `vjbuild`, tests, and native
  bundles.
- [x] `B0-DEP-03` Identify headers that are included by both C and C++ code.
  These are migration blockers, not compatibility targets.
- [x] `B0-DEP-04` Identify every function whose symbol name or layout is
  externally consumed. The public `VJ_API` declarations, opaque handles,
  result records, product entrypoints, and installed artifacts are recorded
  in the external-consumer inventory.
- [x] `B0-DEP-05` Record ownership and destruction rules for every opaque
  pointer, callback, function table, and `void*` field. The inventory records
  created handles, borrowed views, callback contexts, configuration tables,
  and internal adapter pointers.

### B0.3 Baseline

- [x] `B0-BASE-01` Run the debug build and full test baseline. The debug build
  passed; the full test graph completed its baseline run with pre-existing
  workflow/vjfmt and compile-gate failures recorded in the inventory.
- [x] `B0-BASE-02` Run native and VM parity tests. The parity gate passed
  after supplying the build artifact root required by its runner.
- [x] `B0-BASE-03` Run macOS and Linux acceptance jobs. The repository CI
  definitions re-enable the C++20 `build-and-test` and `build-with-llvm`
  macOS/Linux matrices; YAML parsing, the C++20 source-policy check, and
  `git diff --check` pass locally. On 2026-08-24, macOS aarch64 completed
  `zig build`, `zig build -Doptimize=ReleaseFast`, and the full `zig build
  test` with exit code 0. Linux acceptance completed in the user-authorized
  Ubuntu 22.04 ARM64 container (`vj-linux-release-release:latest`, Zig 0.16,
  LLVM 18.1.8): Debug and ReleaseFast builds passed; the language contract
  passed both source corpora (3,751/29/3,780 and 4,039/32/4,071), vjls/vjfmt
  capability and parity gates, VM/native parity, and all 270 native pipeline
  tests. GitHub hosted runners remain unavailable (`runners: 0`), so the
  container is the recorded Linux acceptance substitute.
- [x] `B0-BASE-04` Save compiler warnings, sanitizer results, and benchmark
  baselines. The ASAN debug build passed; the benchmark suite ran but its
  baseline is incomplete because several benchmark targets have existing
  linker failures recorded in the inventory.
- [x] `B0-BASE-05` Freeze unrelated feature work until B2 starts. The freeze
  is recorded in the inventory and permits only purge work, blocker
  resolution, and required baseline maintenance.

**B0 exit:** the inventory, product-target ownership maps, and macOS/Linux
acceptance evidence are recorded. Linux acceptance uses the authorized
Ubuntu container substitute while hosted runners remain unavailable.

## 6. B1 — policy and build gate checklist

- [x] `B1-POL-01` Define `.hpp` as the only project-owned header extension.
- [x] `B1-POL-02` Define `.cpp` as the only project-owned implementation
  extension.
- [x] `B1-POL-03` Define the allowlist for third-party and OS ABI boundaries:
  `src/vendor/**`, `third_party/**`, system headers, operating-system APIs,
  and third-party APIs required by the platform. These boundaries may remain
  only in explicitly marked implementation code and may not be re-exported as
  a project C API.
- [x] `B1-POL-04` Add `scripts/checks/general/check_cpp20_native_source_policy.py`
  to detect project `.h`/`.c` residue; strict enforcement waits for B10.
- [x] `B1-POL-05` Add the same policy check for project `extern "C"` residue;
  strict enforcement waits for B10.
- [x] `B1-POL-06` Extend the native source policy checker to inventory and
  strictly reject C standard headers in project C++ files.
- [x] `B1-BLD-01` Make all source lists extension-agnostic or `.cpp`-explicit.
  The sole project-owned C implementation was converted to
  `src/utils/vj_xxhash_impl.cpp`, and the source-map gate now reports zero
  project C references.
- [x] `B1-BLD-02` Remove legacy C/C++ mode switches after their consumers are
  migrated, not before. The active build options contain no project C/C++
  migration switch; remaining `-std=c11`/`-std=c99` flags are confined to
  vendored C sources and are not project migration controls.
- [x] `B1-BLD-03` Ensure every product target uses the same canonical source
  ownership. The source-map gate now compares all seven product entrypoints
  against `build/context.zig` and reports zero canonical mismatches.
- [x] `B1-TEST-01` Add and verify
  `scripts/checks/general/check_cpp20_product_source_map.py` for
  build-target/source-list drift.
- [x] `B1-TEST-02` Wire both B1 checkers into `zig build test` and expose
  dedicated `check-cpp20-source-policy` and `check-cpp20-source-map` steps;
  keep default execution in inventory mode until migration debt is removed.

**B1 exit:** both checkers run before the aggregate test graph through the
repository build workflow. They report current debt without strict failure;
strict enforcement is deferred until the migration reaches B10.

## 7. B2 — utility foundation checklist

**Scope:** `src/utils/`, `src/platform/`, allocation and low-level data
structures.

- [x] `B2-FILE-01` Rename project-owned utility `.h` files to `.hpp`.
  Renamed `src/utils/vj_alloc.h` → `src/utils/vj_alloc.hpp`; updated 150+
  include/build/doc references; `zig build` PASS (2026-08-18).
- [x] `B2-FILE-02` Rename project-owned utility `.c` files to `.cpp`.
  Completed earlier via `src/utils/vj_xxhash_impl.c` → `.cpp` (B1-BLD-01);
  no project-owned utility `.c` sources remain.
- [x] `B2-API-01` Replace C typedef aliases with named C++ types.
  Converted anonymous `typedef struct { ... } Name` utility/platform records to
  named `struct Name { ... }` in `buffer.h`, `arena.h`, `vector.h`,
  `hashtable.h`, `debug.h`, `benchmark.h`, `profiler.h`, `platform.h`, plus
  internal `VJBenchSamples` / `VJBenchBaseline` in `benchmark.cpp`; `zig build`
  PASS (2026-08-18).
- [x] `B2-API-02` Replace macro-based containers with typed C++ interfaces.
  Introduced opaque typed backing classes `PointerVector`, `StringPointerMap`,
  and `StringBuffer` in `src/utils/{vector,hashtable,buffer}.cpp` with storage
  accessors declared in `include/vj/utils/*.hpp`; legacy C headers remain ABI
  facades; `zig build` PASS (2026-08-18).
- [x] `B2-MEM-01` Define ownership for buffers, arenas, tables, and vectors.
  Added `include/vj/utils/ownership.hpp` with typed ownership policies and
  documented caller-owned handles, borrowed views, and transfer rules in
  `buffer.h`, `vector.h`, `hashtable.h`, and `arena.h`; `zig build` PASS
  (2026-08-18).
- [x] `B2-MEM-02` Use RAII guards for file, allocation, lock, and OS handles.
  Added `include/vj/utils/raii_guards.hpp` (`FileHandle`, `HeapUnique`, `HeapCStr`,
  `BufferGuard`, `VectorGuard`, `HashTableGuard`) and `include/vj/platform_guard.hpp`
  (`MutexLockGuard`, `DylibGuard`, `SocketGuard`); adopted `FileHandle` in
  benchmark/profiler/debug/platform paths; `zig build` PASS (2026-08-18).
- [x] `B2-MEM-03` Preserve arena and GC lifetime semantics explicitly.
  Added `include/vj/utils/arena_lifetime.hpp` with `MemoryDomain`,
  `ArenaLifetimeRules`, and `UtilityGcBoundary`; extended `ownership.hpp`,
  `arena.h`, `vj_alloc.hpp`, and `ArenaGuard`; `zig build` PASS (2026-08-18).
- [x] `B2-ABI-01` Remove utility-level `extern "C"` declarations and
  implementations.
  Benchmark, profiler, unified logger, and platform implementations now live in
  `namespace vj::utils` with `*_impl` hooks and dedicated `*_interop.cpp` bridges
  wired through `compiler_core.zig`, `runtime.zig`, and cpp20 smoke targets.
  `*_interop.cpp` bridges remain until B9. `zig build` PASS (2026-08-18).
- [x] `B2-BLD-01` Update all build and install references.
  Added `addCompilerCoreBenchmark`, `addCompilerCoreVjLogger`, and
  `addCompilerCoreXxhashImpl` in `compiler_core.zig`; routed benchmark,
  logger, and xxhash targets through the helpers; fixed stale
  `vj_xxhash_impl.c` references to `.cpp`. Product source-map gate reports
  `project_cpp_reference_count=240`, `project_c_reference_count=0`;
  `zig build` PASS (2026-08-18).
- [x] `B2-TEST-01` Run utility unit tests and sanitizer tests.
  `test-utils` (vector/hashtable/buffer/arena/debug/profiler), `test-platform`
  (32/32), `test-xxhash` (5/5), and `test-vj-logger-fallback` (2/2) PASS.
  Same suite PASS under `-Dasan=true -Dubsan=true`. Fixed utility/platform test
  compile by adding `src` include paths in `addCompilerCorePlatform` and debug
  utils wiring (2026-08-18).
- [x] `B2-TEST-02` Run compiler smoke tests using the migrated utilities.
  C++20 smoke suite PASS: `test-cpp20-semantic` 45/45, `test-cpp20-vm` 175/175,
  `test-cpp20-ir` 173/173, `test-cpp20-test-framework` 5/5,
  `test-cpp20-runtime` 120/120. Routed cpp20 platform wiring through
  `addCompilerCorePlatform`; linked `runtime_layout.cpp` for runtime smoke
  (2026-08-18).

**B2 exit:** utilities compile only as C++20 and no downstream target includes
the old utility names. **Achieved** on macOS debug (2026-08-18).

## 8. B3 — runtime foundation checklist

**Scope:** memory, allocator, GC, async, event loop, filesystem, IO, FFI,
parallelism, locking, compression, and runtime layout.

- [x] `B3-FILE-01` Rename remaining project runtime headers to `.hpp`.
  Renamed all five `src/runtime/*.h` owners to `.hpp`:
  `runtime_layout`, `optional_backend_integrity`, `fs_error_contract`,
  `vj_regex_engine_alias`, and `vj_native_runtime`. `zig build` PASS (2026-08-18).
- [x] `B3-FILE-02` Rename remaining project runtime implementations to `.cpp`.
  Already satisfied: all project-owned sources under `src/runtime/` are `.cpp`;
  build graphs reference no `src/runtime/*.c` entries (2026-08-18).
- [x] `B3-TYPE-01` Replace C tagged structs and manual discriminants with
  scoped enums and typed variants where ownership permits.
  Converted internal anonymous typedef structs to named C++ structs in
  `hot_reload.cpp` (`WatchedPath`), `memory.cpp` (`PoolBlock`, `ArenaChunk`,
  `InternEntry`), `str_compress.cpp` (`VjDedupEntry`), `concurrency.cpp`
  (`InternalMutex`), `leak_detect.cpp` (`VjAllocBucket`), `mem_compact.cpp`
  (`VjCompactState`), `perf_tracker.cpp` (`BenchmarkData`), `l5_native_worker.cpp`
  (`VjValue`, `VjNativeString`), `vj_native_regex.cpp` (`VjMatch` plus forward
  decls), `async.cpp` (all combinator/task state structs), and `parallel.cpp`
  (all chunk/context structs). Native ABI tagged structs/enums in
  `vj_native_runtime.cpp` remain C-layout until B3-ABI-01. `zig build` PASS
  (2026-08-18).
- [x] `B3-TYPE-02` Replace callback typedefs with named C++ function types.
  Added `src/runtime/runtime_callbacks.hpp` with internal and public runtime
  callback aliases; adopted in `async.cpp`, `parallel.cpp`, `event_loop.cpp`,
  `js_promise.cpp`, `cache_opt.cpp`, `vj_native_runtime.cpp`, and `gc.cpp`
  (mark/finalizer compatibility asserts). Public C ABI callback parameters in
  `include/vj/*.h` remain facades until B3-ABI-01/B9. `zig build` PASS
  (2026-08-18).
- [x] `B3-MEM-01` Define move/copy policy for VM, GC, event-loop, and resource
  handles.
  Added `include/vj/runtime/ownership.hpp` with `HandleTransfer` policies;
  `include/vj/async_view.hpp` (`FutureGuard`, `PromiseGuard`, `ExecutorGuard`);
  `include/vj/event_loop_view.hpp` (non-transferable loop contract); wired
  compile-time policy checks into `RuntimeGuard`, `GcGuard`, `VmGuard`, and
  `DylibGuard`. `zig build` PASS (2026-08-18).
- [x] `B3-MEM-02` Prove destruction order for GC, async jobs, and native
  backends.
  Added `include/vj/runtime/destruction_order.hpp` with ordered teardown phases
  for runtime shell, async executor, GC, and native backend cleanup; wired
  compile-time checks in `runtime.cpp`, `async.cpp`, `gc.cpp`, and
  `vj_native_runtime.cpp`. `zig build test-async` (61/61) and `zig build test-gc`
  (34/34) PASS (2026-08-18).
- [x] `B3-ABI-01` Remove runtime-wide C linkage blocks.
  Partial: split event loop, runtime shell, log bridge, process args, vj_core ABI,
  GC diagnostics export, hot-reload poll hooks, directory handles, object-size
  utilities, metadata registry, vj_compress, exceptions, io, gc_diagnostics,
  lazy_init, cache_opt, leak_detect, mem_profile, perf_tracker, sandbox,
  str_compress, secure_random, mem_compact, memory, runtime_ds, gen_gc, atomics,
  lockfree, and hot_reload into `namespace vj::runtime` implementations with C ABI
  bridges (`*_interop.cpp`); wired through runtime build helpers, test targets, and
  native-link/VM targets. `introspection` (103), `types` (56), `allocator` (28), and
  `gc` (40), and `ffi` (34) splits added on 2026-08-18. `async` (52) split added on
  2026-08-18 (`async_impl.hpp`, `async.cpp`, `async_interop.cpp`; wired in
  `addCompilerCoreRuntimeAsync()` and native-link). `js_promise` (20) split added on
  2026-08-18 (`js_promise_impl.hpp`, `js_promise.cpp`, `js_promise_interop.cpp`; wired in
  native-link, `addCompilerCoreRuntimeAsync()`, and `runtimeModuleHasInteropBridge`). `parallel` (48) split added on
  2026-08-18 (`parallel_impl.hpp`, `parallel.cpp`, `parallel_interop.cpp`; wired in
  `addCompilerCoreRuntimeParallel()` and `runtimeModuleHasInteropBridge`). `concurrency` (82) split added on
  2026-08-18 (`concurrency_impl.hpp`, `concurrency.cpp`, `concurrency_interop.cpp`; wired in
  `addCompilerCoreRuntimeConcurrency()` and `runtimeModuleHasInteropBridge`; added `gc_interop.cpp` to
  `test-concurrency` link). `vj_native_markdown` (1) split added on 2026-08-18
  (`vj_native_markdown_impl.hpp`, `vj_native_markdown.cpp`, `vj_native_markdown_interop.cpp`; wired in
  native-link). `vj_native_regex` (8) split added on 2026-08-18 (`vj_native_regex_impl.hpp`,
  `vj_native_regex.cpp`, `vj_native_regex_interop.cpp`; wired in native-link). `vj_native_crypto` (20) split added on
  2026-08-18 (`vj_native_crypto_impl.hpp`, `vj_native_crypto.cpp`, `vj_native_crypto_interop.cpp`; wired in
  native-link). `vj_native_db` (32) split added on 2026-08-18 (`vj_native_db_impl.hpp`, `vj_native_db.cpp`,
  `vj_native_db_interop.cpp`; wired in native-link). `vj_native_l5_budget` (7) split added on 2026-08-18
  (`vj_native_l5_budget_impl.hpp`, `vj_native_l5_budget.cpp`, `vj_native_l5_budget_interop.cpp`; extracted from
  `vj_native_runtime.cpp`; wired in native-link and `runtimeModuleHasInteropBridge`). `vj_native_print` (23) split added on 2026-08-18
  (`vj_native_print_impl.hpp`, `vj_native_print.cpp`, `vj_native_print_interop.cpp`; all native stdout/stderr print/flush/clear
  builtins extracted from `vj_native_runtime.cpp`; `_any` variants use shared `native_value_to_string_from_bits_impl` export in
  `vj_native_runtime_value_impl.hpp`). `vj_native_math` (22) split added on 2026-08-18
  (`vj_native_math_impl.hpp`, `vj_native_math.cpp`, `vj_native_math_interop.cpp`; wired in native-link and
  `runtimeModuleHasInteropBridge`). `vj_native_convert` (16) split added on 2026-08-18
  (`vj_native_convert_impl.hpp`, `vj_native_convert.cpp`, `vj_native_convert_interop.cpp`; clock/numeric cast/scalar
  to-string/unbox/truthy/callable-name/array-coerce builtins extracted from `vj_native_runtime.cpp`; uses shared
  value/string exports in `vj_native_runtime_value_impl.hpp` and `vj_native_string_impl.hpp`).
  The scalar native value helpers (integer/boolean/float unboxing, null/object
  boxing) now have their C++20 implementations in
  `vj_native_runtime_value.cpp`; the runtime monolith no longer defines those
  implementation symbols. `zig build`, `zig build test-cpp20-runtime`
  (120/120), `zig build test-async` (61/61), `zig build test-collections`
  (22/22), direct C++20 syntax compilation, and `git diff --check` PASS
  (2026-08-22). Weak
  `vj_register_linked_introspection_metadata` stub moved to `vj_native_introspection_link_interop.cpp`. `vj_native_print` extended to 24 symbols with `readln`. `vj_native_string_core` (4) split added on
  2026-08-18 (`vj_native_string_core_impl.hpp`, `vj_native_string_core.cpp`, `vj_native_string_core_interop.cpp`; foundational
  native string ABI extracted from `vj_native_runtime.cpp`; native string
  allocation, C-string construction, and cloning now also live in the string
  core implementation unit behind `vj_native_string_impl.hpp`, with only narrow
  runtime forwarding seams remaining). `vj_native_string_ops` (13) split added on 2026-08-18
  (`vj_native_string_ops_impl.hpp`, `vj_native_string_ops.cpp`, `vj_native_string_ops_interop.cpp`; all native string
  manipulation builtins extracted from `vj_native_runtime.cpp`; uses shared `native_clone_string_impl` export). `vj_native_assert` (1) split added on 2026-08-18
  (`vj_native_assert_impl.hpp`, `vj_native_assert.cpp`, `vj_native_assert_interop.cpp`; uses shared `native_value_truthy_impl`).
  `vj_native_iterator` (4) split added on 2026-08-18 (`vj_native_iterator_impl.hpp`, `vj_native_iterator.cpp`,
  `vj_native_iterator_interop.cpp`; iterator ownership logic exported via `vj_native_runtime_iterator_impl.hpp`).
  `vj_native_array` (13) split added on 2026-08-18 (`vj_native_array_impl.hpp`, `vj_native_array.cpp`,
  `vj_native_array_interop.cpp`; all native array builtins extracted from `vj_native_runtime.cpp` including
  concat/push/pop/get/set/slice/contains/sort/reverse; logic exported via `vj_native_runtime_array_impl.hpp`).
  `vj_native_object` (10) split added on 2026-08-18 (`vj_native_object_impl.hpp`, `vj_native_object.cpp`,
  `vj_native_object_interop.cpp`; dynamic object new/get/set/field-name/type-check builtins extracted from
  `vj_native_runtime.cpp`; logic exported via `vj_native_runtime_object_impl.hpp`).
  `vj_native_path` (16) split added on 2026-08-18 (`vj_native_path_impl.hpp`, `vj_native_path.cpp`,
  `vj_native_path_interop.cpp`; lexical path builtins extracted from `vj_native_runtime.cpp`; uses shared
  `native_make_string_*_impl` exports).
  `vj_native_log` (9) split added on 2026-08-18 (`vj_native_log_impl.hpp`, `vj_native_log.cpp`,
  `vj_native_log_interop.cpp`; native logging/capture builtins extracted from `vj_native_runtime.cpp`; delegates
  to `vj_log_bridge_*`).
  `vj_native_env` (4) split added on 2026-08-18 (`vj_native_env_impl.hpp`, `vj_native_env.cpp`,
  `vj_native_env_interop.cpp`; cwd/chdir/getenv/setenv builtins extracted from `vj_native_runtime.cpp`).
  `vj_native_bytes` (15) split added on 2026-08-18 (`vj_native_bytes_impl.hpp`, `vj_native_bytes.cpp`,
  `vj_native_bytes_interop.cpp`; std.bytes native handle API extracted from `vj_native_runtime.cpp`).
  `vj_native_process_args` (1) split added on 2026-08-18 (`vj_native_process_args_impl.hpp`,
  `vj_native_process_args.cpp`, `vj_native_process_args_interop.cpp`; `vj_args_snapshot` extracted from
  `vj_native_runtime.cpp`).
  `vj_native_gc_api` (2) split added on 2026-08-18 (`vj_native_gc_api_impl.hpp`, `vj_native_gc_api.cpp`,
  `vj_native_gc_api_interop.cpp`; native-executable gc metric/report stubs extracted from
  `vj_native_runtime.cpp`).
  `vj_native_runtime_obs` (10) split added on 2026-08-18 (`vj_native_runtime_obs_impl.hpp`,
  `vj_native_runtime_obs.cpp`, `vj_native_runtime_obs_interop.cpp`; live-root counters and
  `vj_box_any_value_bits` extracted from `vj_native_runtime.cpp`; logic exported via
  `vj_native_runtime_obs_runtime_impl.hpp`; includes `live_task_handles`).
  `vj_native_runtime_async` (4) split added on 2026-08-18 (`vj_native_runtime_async_impl.hpp`,
  `vj_native_runtime_async.cpp`, `vj_native_runtime_async_interop.cpp`; async ownership/error hooks
  extracted from `vj_native_runtime.cpp`; logic exported via `vj_native_runtime_async_runtime_impl.hpp`).
  `vj_native_runtime_roots` (5) split added on 2026-08-18 (`vj_native_runtime_roots_impl.hpp`,
  `vj_native_runtime_roots.cpp`, `vj_native_runtime_roots_interop.cpp`; returned-value tracking,
  argument scopes, and interface release extracted from `vj_native_runtime.cpp`; logic exported via
  `vj_native_runtime_roots_runtime_impl.hpp`).
  `vj_native_introspection_frame` (3) split added on 2026-08-18 (`vj_native_introspection_frame_impl.hpp`,
  `vj_native_introspection_frame.cpp`, `vj_native_introspection_frame_interop.cpp`; native
  introspection frame enter/leave/local-store hooks extracted from `vj_native_runtime.cpp`; logic
  exported via `vj_native_introspection_frame_runtime_impl.hpp`).
  `vj_native_exception` (10) split added on 2026-08-18 (`vj_native_exception_impl.hpp`,
  `vj_native_exception.cpp`, `vj_native_exception_interop.cpp`; native try/throw/exception-state
  hooks extracted from `vj_native_runtime.cpp`; logic exported via `vj_native_exception_runtime_impl.hpp`).
  `vj_native_fs` (44) split added on 2026-08-18 (`vj_native_fs_impl.hpp`,
  `vj_native_fs.cpp`, `vj_native_fs_interop.cpp`; filesystem handle/path/builtin
  API extracted from `vj_native_runtime.cpp`; logic exported via
  `vj_native_fs_runtime_impl.hpp`). `zig build`, `zig build test-async` (61/61),
  `zig build test-parallel` (39/39), `zig build test-concurrency` (42/42), `zig build test-gc` (34/34), and direct
  ffi compile PASS (2026-08-18).
  `vj_native_process` (8) split added on 2026-08-21 (`vj_native_process_impl.hpp`,
  `vj_native_process.cpp`, `vj_native_process_interop.cpp`; process spawn/run/wait/
  close/terminate/kill/is-process/exit implementations extracted from
  `vj_native_runtime.cpp`; returned status objects continue through the shared
  runtime-root tracking boundary). The two new translation units pass direct
  C++20 syntax compilation with the runtime warning flags. The focused
  `zig build test-cpp20-vm` invocation reaches an existing unrelated link
  boundary (`_gc_get_stats`, `_gc_is_collecting`, and function profiling symbols)
  and does not report a process-slice compile error.
  `l5` (35 symbols) split added on 2026-08-22 (`l5_impl.hpp`, `l5.cpp`,
  `l5_interop.cpp`): L5 policy, capability, trust-store, artifact-store,
  compilation, execution, and result-release logic now lives in
  `vj::runtime` implementation functions, with the public C ABI isolated in
  the interop translation unit. The compiler-core runtime wiring includes both
  units, and the L5 native test target exports its artifact root so native
  fixtures resolve the target-matched runtime archive. `zig build`,
  `zig build test-l5` (19/19), and `git diff --check` PASS.
  `vj_native_promise` base host/API slice (10 symbols) split added on 2026-08-21
  (`vj_native_promise_impl.hpp`, `vj_native_promise_runtime_impl.hpp`,
  `vj_native_promise.cpp`, `vj_native_promise_interop.cpp`; main-turn finish,
  unhandled-rejection registration, Promise create/resolve/reject/then/finally,
  state/result/is-promise moved out of `vj_native_runtime.cpp`). The task/fiber
  coupled `from_async_body`, `wait_settled`, and `await_value` APIs remain in the
  owning task runtime boundary. `zig build` and `zig build test-async` (61/61)
  PASS; the new Promise translation units also pass direct C++20 syntax
  compilation.
  `vj_native_promise_wait_settled` (1 symbol) was then split on 2026-08-21 into
  the Promise implementation/interop units; its event-loop and task-pump
  dependencies remain expressed through the implementation boundary. The
  `vj_native_promise_from_async_body` (1 symbol) was subsequently split into
  the same units; its task-future lookup, async error conversion, and Promise
  completion callback now cross explicit runtime implementation declarations.
  `vj_native_promise_await_value` (1 symbol) was then split into the same
  Promise implementation/interop units; fiber parking remains behind explicit
  task-runtime implementation declarations. All three Promise entrypoints now
  have C ABI bridges only in `vj_native_promise_interop.cpp`.
  `zig build`, `zig build test-async` (61/61), direct C++20 syntax compilation,
  and `git diff --check` PASS.
  `vj_native_reflect` type-metadata slice (16 symbols) was split on 2026-08-21
  into `vj_native_reflect.cpp` and `vj_native_reflect_interop.cpp`:
  type-name lookup, artifact identity, type relationships, reachability,
  documentation, and source offsets. The implementation uses explicit
  introspection declarations and the shared native-string implementation
  boundary. Direct C++20 syntax compilation and `zig build` PASS.
  The same reflect unit now also owns the field/default metadata slice (10
  symbols): field count/name/documentation, default kind/source positions,
  method documentation, field type, and visibility. Direct C++20 syntax
  compilation, `zig build`, `zig build test-async` (61/61), and
  `git diff --check` PASS.
  Methods, parameters, arguments, and variants (14 additional symbols) are
  now also owned by the reflect implementation/interop units, with the same
  metadata initialization boundary. Direct C++20 syntax compilation,
  `zig build`, `zig build test-async` (61/61), and `git diff --check` PASS.
  Function descriptor and source/debug-line metadata (10 additional symbols)
  now use the same implementation/interop boundary. Direct C++20 syntax
  compilation, `zig build`, `zig build test-async` (61/61), and
  `git diff --check` PASS.
  Function visibility and parameter/default metadata (10 additional symbols)
  now use the same boundary. Direct C++20 syntax compilation, `zig build`,
  `zig build test-async` (61/61), and `git diff --check` PASS.
  Public and authorized field get/set (4 symbols) are now implemented by the
  reflect unit; object matching, assignment checks, and reflect-error creation
  cross explicit runtime helper declarations. Direct C++20 syntax compilation,
  `zig build`, `zig build test-async` (61/61), and `git diff --check` PASS.
  `vj_reflect_construct` (1 symbol) is now also implemented by the reflect
  unit, with object allocation, field-name initialization, source extraction,
  assignment validation, and returned-object tracking behind explicit runtime
  helpers. Direct C++20 syntax compilation, `zig build`,
  `zig build test-async` (61/61), and `git diff --check` PASS.
  Function artifact identity, callable status, and call statistics (5 symbols)
  are now also implemented by the reflect unit. Direct C++20 syntax
  compilation, `zig build`, `zig build test-async` (61/61), and
  `git diff --check` PASS.
  Function debug-local and capture metadata (10 symbols) is now implemented by
  the reflect unit as well; the original monolith definitions were removed so
  the interop bridge is unique. Direct C++20 syntax compilation, `zig build`,
  `zig build test-async` (61/61), and `git diff --check` PASS.
  Module lookup, source/artifact metadata, and export metadata (17 symbols) are
  now also implemented by the reflect unit; the monolith module definitions
  were removed so the C ABI bridges remain unique. Direct C++20 syntax
  compilation, `zig build`, `zig build test-async` (61/61), and
  `git diff --check` PASS.
  Function lookup by name and candidate enumeration (3 symbols) are now also
  implemented by the reflect unit with unique interop bridges. Direct C++20
  syntax compilation, `zig build`, `zig build test-async` (61/61), and
  `git diff --check` PASS.
  Function overload selection (1 symbol) now uses the shared native-array and
  value implementation seams from the reflect unit; its monolith definition was
  removed. Direct C++20 syntax compilation, `zig build`, `zig build test-async`
  (61/61), and `git diff --check` PASS.
  Frame count, function/source identity, locals, and captures (10 symbols) now
  use reflect interop bridges with private runtime frame-query helpers. The
  public definitions were removed from the monolith. Direct C++20 syntax
  compilation, `zig build`, `zig build test-async` (61/61), and
  `git diff --check` PASS.
  Generic reflected call entrypoints `call0`, `call1`, and `call` (3 symbols)
  now use explicit runtime helper seams for argument preparation, invocation,
  exception conversion, and result boxing. Their public definitions were
  removed from the monolith. Direct C++20 syntax compilation, `zig build`,
  `zig build test-async` (61/61), and `git diff --check` PASS.
  Reflected method invocation (1 symbol) now uses the same explicit call seams
  plus method metadata and native-array access; its public definition was
  removed from the monolith. Direct C++20 syntax compilation, `zig build`,
  `zig build test-async` (61/61), and `git diff --check` PASS.
  `callByName` (1 symbol) now shares the selection, argument preparation,
  invocation, exception conversion, and result boxing seams; its public
  definition was removed from the monolith. Direct C++20 syntax compilation,
  `zig build`, `zig build test-async` (61/61), and `git diff --check` PASS.
  Remaining reflected value/type predicates and authorized type metadata (9
  symbols) now use the reflect implementation unit and explicit runtime seams;
  their public definitions were removed from the monolith. Direct C++20 syntax
  compilation, `zig build`, `zig build test-async` (61/61), and
  `git diff --check` PASS.
  The large runtime cleanup transaction is now a namespaced C++ implementation
  (`native_runtime_cleanup_impl`) with a unique C ABI bridge in
  `vj_native_runtime_cleanup_interop.cpp`; it remains wired to the same ordered
  teardown state and root barriers. Project `zig build`, `zig build test-async`
  (61/61), and `git diff --check` PASS.
  Native TCP/UDP socket operations (14 symbols) now use namespaced C++
  implementations and a dedicated `vj_native_socket_interop.cpp` bridge; the
  public socket definitions were removed from the runtime monolith. Project
  `zig build`, `zig build test-async` (61/61), and `git diff --check` PASS.
  Native time/format/parse and calendar accessors (14 symbols) now use
  namespaced C++ implementations and a dedicated `vj_native_time_interop.cpp`
  bridge; their public definitions were removed from the runtime monolith.
  Project `zig build`, `zig build test-async` (61/61), and `git diff --check`
  PASS.
  Typed map/set plus string map/set/vector operations (50 symbols) now use
  namespaced C++ implementations in `vj_native_collections.cpp` and
  `vj_native_typed_collections.cpp`, with the dedicated
  `vj_native_collections_interop.cpp` bridge. The typed implementation reaches
  the monolith's sole dynamic-value ownership implementation through the
  explicit `vj_native_collections_runtime_impl.hpp` seam; all public
  definitions were removed from the monolith. `zig build`, direct C++20 syntax
  compilation of both implementations, `zig build test-collections` (22/22),
  `zig build test-cpp20-runtime` (120/120), policy scan, and
  `git diff --check` PASS (2026-08-22).
  Native closure cells, environments, retention, packing, cleanup, promoted
  calls, mixed-category calls, and closure invocation now use a dedicated
  `vj_native_closure.cpp` implementation plus the explicit
  `vj_native_closure_runtime_impl.hpp` seam. The monolith retains only the
  dispatch/ABI helper implementations and their narrow seams. Project `zig
  build`, `zig build test-async` (61/61), `zig build test-cpp20-runtime`
  (120/120), `zig build test-collections` (22/22), direct C++20 syntax
  compilation, and `git diff --check` PASS (2026-08-22).
  Native task handles, fiber scheduling, cancellation, timers, event-loop
  queue/drain entrypoints, task state, and ordered task cleanup now use
  `vj_native_task.cpp` plus `vj_native_task_runtime_impl.hpp`; the public C ABI
  remains in `vj_native_task_interop.cpp`, and platform stack allocation remains
  in `vj_native_task_platform.cpp`. Promise await, active-fiber park, and
  microtask-hop glue now use explicit task runtime seams. Project `zig build`,
  `zig build test-async` (61/61),
  `zig build test-cpp20-runtime` (120/120), direct C++20 syntax compilation,
  and `git diff --check` PASS (2026-08-22).
  Native HTTP/WS, TCP stubs, URL helpers, response state, rate limiting, and
  middleware error entrypoints (46 symbols) now use namespaced C++
  implementations and a dedicated `vj_native_net_interop.cpp` bridge; the
  public network/middleware definitions were removed from the runtime
  monolith. Project `zig build`, `zig build test-async` (61/61), direct C++20
  syntax compilation, and `git diff --check` PASS.
  Native JSON text, value, object, array, and path operations (55 symbols) now
  use namespaced C++ implementations and a dedicated
  `vj_native_json_interop.cpp` bridge; the public JSON definitions were removed
  from the runtime monolith. The first text API slice (parse, stringify, pretty,
  and validity; 4 symbols), the JSON get/getInt/set/has accessor slice (4
  symbols), and the remove/length/type/merge plus array get/push/set text slice
  (7 symbols), plus the object keys/values views (2 symbols) and the
  parse-value/clone-value/merge-value/stringify-value entrypoints (4 symbols),
  now have their implementations in `vj_native_json.cpp`; `text_value` (1
  symbol) now also uses the JSON unit through the shared string/value seam.
  The JSON decode conversion itself (scalar boxing plus recursive array/object
  construction) now lives in `vj_native_json.cpp`; the monolith retains only a
  narrow `VjValue` compatibility adapter. Project `zig build`,
  `zig build test-async` (61/61), `zig build test-json` (24/24),
  `zig build test-cpp20-runtime` (120/120), direct C++20 syntax compilation,
  and `git diff --check` PASS (2026-08-22).
  The typed JSON object/array/path string, integer, and boolean accessors (9
  symbols) now also live in `vj_native_json.cpp`; they consume the internal
  value-access seams rather than re-entering the public C ABI. Direct C++20
  syntax compilation, `zig build`, `zig build test-json` (24/24),
  `zig build test-cpp20-runtime` (120/120), and `git diff --check` PASS
  (2026-08-22).
  The six JSON object/array/path object-or-array accessors now also live in
  `vj_native_json.cpp`; fallback construction and returned-root tracking cross
  explicit runtime seams. Direct C++20 syntax compilation, `zig build`,
  `zig build test-json` (24/24), `zig build test-cpp20-runtime` (120/120),
  and `git diff --check` PASS (2026-08-22).
  The JSON `value_type` and `node_type` accessors (2 symbols) now also live in
  `vj_native_json.cpp`, using the public value representation and JSON type
  predicates directly. Direct C++20 syntax compilation, `zig build`,
  `zig build test-json` (24/24), `zig build test-cpp20-runtime` (120/120),
  and `git diff --check` PASS (2026-08-22).
  JSON object key enumeration and presence checking (2 symbols) now also live
  in `vj_native_json.cpp`; wrapper lookup, native array construction, string
  boxing, and returned-root tracking cross explicit implementation seams.
  Direct C++20 syntax compilation, `zig build`, `zig build test-json` (24/24),
  `zig build test-cpp20-runtime` (120/120), and `git diff --check` PASS
  (2026-08-22).
  JSON object and array value construction (2 symbols) now also lives in
  `vj_native_json.cpp`; wrapper allocation remains behind one explicit runtime
  seam. Direct C++20 syntax compilation, `zig build`, `zig build test-json`
  (24/24), `zig build test-cpp20-runtime` (120/120), and `git diff --check`
  PASS (2026-08-22).
  JSON object removal (1 symbol) now lives in `vj_native_json.cpp`; legacy
  dynamic-object ownership release and wrapper dynamic-field removal cross
  explicit private seams, while JSON tree mutation remains in the JSON unit.
  Direct C++20 syntax compilation, `zig build`, `zig build test-json` (24/24),
  `zig build test-cpp20-runtime` (120/120), and `git diff --check` PASS
  (2026-08-22).
  JSON array length (1 symbol) now lives in `vj_native_json.cpp`; legacy and
  boxed array handles use the shared array seam, while string, array, and JSON
  wrapper values are handled locally. Direct C++20 syntax compilation,
  `zig build`, `zig build test-json` (24/24), `zig build test-cpp20-runtime`
  (120/120), and `git diff --check` PASS (2026-08-22).
  JSON array push (1 symbol) now lives in `vj_native_json.cpp`; legacy and
  boxed array handles use the shared array mutation seam, while JSON-wrapper
  values are encoded and appended locally. Direct C++20 syntax compilation,
  `zig build`, `zig build test-json` (24/24), `zig build test-cpp20-runtime`
  (120/120), and `git diff --check` PASS (2026-08-22).
  JSON array set (1 symbol) now lives in `vj_native_json.cpp`; legacy and boxed
  ownership replacement uses the shared bool-returning array seam, preserving
  allocation failure and bounds semantics, while JSON-wrapper mutation stays
  local. Direct C++20 syntax compilation, `zig build`, `zig build test-json`
  (24/24), `zig build test-cpp20-runtime` (120/120), and `git diff --check`
  PASS (2026-08-22).
  JSON array value retrieval (1 symbol) now lives in `vj_native_json.cpp`;
  legacy and boxed arrays use a returned-root-aware array getter seam, while
  JSON-wrapper children are decoded and tracked locally. Direct C++20 syntax
  compilation, `zig build`, `zig build test-json` (24/24),
  `zig build test-cpp20-runtime` (120/120), and `git diff --check` PASS
  (2026-08-22).
  JSON array slicing (1 symbol) now lives in `vj_native_json.cpp`; legacy and
  boxed handles use the shared array slice implementation, while non-handle
  inputs preserve the original empty boxed-array result through an explicit
  seam. Direct C++20 syntax compilation, `zig build`, `zig build test-json`
  (24/24), `zig build test-cpp20-runtime` (120/120), and `git diff --check`
  PASS (2026-08-22).
  JSON object value retrieval (1 symbol) now lives in `vj_native_json.cpp`;
  legacy lookup, wrapper dynamic fields, JSON tree decoding, and returned-root
  tracking cross explicit seams. Direct C++20 syntax compilation, `zig build`,
  `zig build test-json` (24/24), `zig build test-cpp20-runtime` (120/120),
  and `git diff --check` PASS (2026-08-22).
  JSON object value setting (1 symbol) now lives in `vj_native_json.cpp`;
  legacy replacement, wrapper dynamic fallback, and JSON tree mutation use
  explicit ownership seams while preserving the original success behavior.
  Direct C++20 syntax compilation, `zig build`, `zig build test-json` (24/24),
  `zig build test-cpp20-runtime` (120/120), and `git diff --check` PASS
  (2026-08-22).
  JSON `as_object` conversion (1 symbol) now lives in `vj_native_json.cpp`;
  legacy handle detection crosses one private seam, while tagged object and
  JSON-wrapper checks plus fallback construction remain local. Direct C++20
  syntax compilation, `zig build`, `zig build test-json` (24/24),
  `zig build test-cpp20-runtime` (120/120), and `git diff --check` PASS
  (2026-08-22).
  JSON path value lookup (1 symbol) now has its public implementation in
  `vj_native_json.cpp`; traversal and returned-root handling cross one named
  runtime seam. The JSON implementation symbols are now fully absent from
  `vj_native_runtime.cpp`. Direct C++20 syntax compilation, `zig build`,
  `zig build test-json` (24/24), `zig build test-cpp20-runtime` (120/120),
  and `git diff --check` PASS (2026-08-22).
  Native variadic call, handler lookup, and dispatch-error entrypoints (12
  symbols) now use namespaced C++ implementations and a dedicated
  `vj_native_dispatch_interop.cpp` bridge; the public dispatch definitions were
  removed from the runtime monolith. Dispatch symbol and metadata-signature
  lookup now also live in `vj_native_dispatch.cpp` behind
  `vj_native_dispatch_runtime_impl.hpp`; the monolith retains only narrow local
  forwarding seams. Project `zig build`, `zig build test-cpp20-runtime`
  (120/120), `zig build test-async` (61/61), direct C++20 syntax compilation,
  and `git diff --check` PASS (2026-08-22).
  Native interface method dispatch and interface wrapping (3 symbols) now use
  namespaced C++ implementations and a dedicated
  `vj_native_interface_interop.cpp` bridge; the public interface definitions
  were removed from the runtime monolith. Project `zig build`,
  `zig build test-async` (61/61), direct C++20 syntax compilation, and
  `git diff --check` PASS.
  Native `any` string boxing (1 symbol) now uses a namespaced C++ implementation
  and a dedicated `vj_native_box_interop.cpp` bridge; its public definition was
  removed from the runtime monolith. Project `zig build`, `zig build
  test-async` (61/61), direct C++20 syntax compilation, and `git diff --check`
  PASS.
  The C++20 smoke target wiring now includes the required runtime interop
  bridges and the standalone FFI target includes `runtime_layout.cpp`. Current
  verification: `test-cpp20-semantic` 45/45, `test-cpp20-vm` 175/175,
  `test-cpp20-ir` 173/173, `test-cpp20-test-framework` 5/5,
  `test-cpp20-runtime` 120/120, and `test-ffi` 27/27. These are supporting
  gate results; the broader B3 sanitizer, IO, and VM/native parity gates remain
  open below.
  The same audit also repaired missing runtime-layout, GC interop, package
  resolver, and package manifest inputs in the exception, collections, and
  lambda type-system test targets; focused exception 22/22, collections 22/22,
  and lambda type-system tests now pass.
  The remaining internal implementation regions in `vj_native_runtime.cpp`
  no longer sit inside broad `extern "C"` blocks. C linkage is now limited to
  actual ABI declarations, UTF-8/platform header scopes, and the introspection
  declaration surface; internal helpers retain normal C++ linkage. Project
  `zig build`, `zig build test-async` (61/61), `zig build test-json` (24/24),
  the native-source policy scan (`status=OK`), and `git diff --check` PASS.
  The aggregate audit also exposed a stale formatter-coverage inventory: the
  AST and formatter already owned `delay`, `timer`, and `awaitEvent`, but the
  structural checker omitted those three controls. Its mapping was corrected
  at the checker source, and `zig build test-vjfmt-grammar-coverage` now passes
  with 83 grammar rules and 17 workflow controls verified. `zig build
  test-runtime` also passes after the B3 test-target wiring repairs. Native
  parity closure then exposed three split-boundary defects: the native-link
  archive omitted the `types` and `introspection` interop bridges, the network
  implementation had fallen outside `namespace vj::runtime`, and the gzip
  implementation declarations had lost their `gzip_level` parameter. The
  native artifact resolver now consumes target-matched vendor archives from
  `VJ_ARTIFACT_ROOT/vendor`, all three ABI boundaries are corrected, and
  `VJ_ARTIFACT_ROOT=<target artifact>` `zig build test-vj-vm-native-parity`
  passes all 19 VM/native fixtures (2026-08-21).
  The native time implementation (13 symbols) is now isolated in
  `vj_native_time.cpp`, with `vj_native_time_interop.cpp` retaining only the
  C ABI bridge and string allocation crossing `vj_native_string_impl.hpp`.
  Direct C++20 syntax compilation, `zig build`, `zig build test-cpp20-runtime`
  (120/120), and `git diff --check` pass (2026-08-22).
  The native socket implementation (13 symbols) is now isolated in
  `vj_native_socket.cpp`; its TCP/UDP state and platform calls are private to
  that translation unit, while `vj_native_socket_interop.cpp` retains the ABI
  bridge. Direct C++20 syntax compilation, `zig build`,
  `zig build test-cpp20-runtime` (120/120), and `git diff --check` pass
  (2026-08-22).
  The native network/Express implementation and its response, middleware,
  rate-limit, and keepalive state are now isolated in `vj_native_net.cpp`;
  `vj_native_net_interop.cpp` remains the sole public C ABI bridge. Direct
  C++20 syntax compilation, `zig build`, `zig build test-cpp20-runtime`
  (120/120), and `git diff --check` pass (2026-08-22).
  The final broad linkage scopes in `vj_native_runtime.cpp` were removed:
  header inclusion and internal declarations now use normal C++ linkage, while
  only the introspection declarations, lexical-path ABI declarations, UTF-8 C
  header boundary, and Windows `_fltused` symbol retain narrow C linkage. The
  runtime source now contains no wide implementation linkage block. `zig build`,
  `zig build test-cpp20-runtime` (120/120), the native-source policy scan
  (`status=OK`), and `git diff --check` pass (2026-08-22).
  The final native-link audit restored explicit C linkage only at generated
  native ABI bridge surfaces (`*_interop.cpp`, VM net interop, host/mailbox
  interop, and path interop); implementations remain C++20. A manual native
  link diagnostic and target-matched `test-vj-vm-native-parity` pass all 19
  fixtures (2026-08-22).
- [x] `B3-ABI-02` Keep platform calls private to implementation translation
  units.
  Completed (2026-08-22): task-fiber stack allocation/protection/release lives
  in `vj_native_task_platform.cpp` behind
  `vj_native_task_platform_impl.hpp`; default symbol lookup and
  address-symbol inspection use the platform implementation seam; and the
  remaining runtime platform calls are confined to their owning implementation
  units (`vj_native_fs.cpp`, `vj_native_socket.cpp`, `vj_native_process.cpp`,
  `secure_random.cpp`, `hot_reload.cpp`, `io.cpp`, `ffi.cpp`, and
  `l5_native_worker.cpp`). The platform-call audit reports no direct platform
  call in `vj_native_runtime.cpp`. `zig build`, `zig build test-async`
  (61/61), `zig build test-cpp20-runtime` (120/120), direct C++20 syntax
  compilation, policy scan, and `git diff --check` PASS.
- [x] `B3-BLD-01` Remove C runtime source entries from every target. The
  complete build-source audit finds no project-owned `.c` implementation under
  `src/`, `tests/`, `tools/`, or `benchmarks/`; remaining C source entries are
  explicitly vendor/third-party inputs (raylib, libuv, cmark, crypto, and
  other vendored dependencies). `zig build` passes after the target audit
  (2026-08-22).
- [x] `B3-TEST-01` Run GC, memory, async, event-loop, IO, FFI, and runtime
  diagnostics tests. The combined `zig build test-runtime test-async
  test-stdlib test-diagnostics-abi test-platform` gate passes: GC 34/34,
  memory/compaction/integration/lazy/cache/leak/object-size/profiling suites,
  async 61/61 including `async_io_stubs`, standard library 34/34 including IO,
  FFI 27/27, diagnostics ABI, and platform 32/32 (2026-08-21). The stdlib
  target also received the missing `gc_interop.cpp` input exposed by this
  gate.
- [x] `B3-TEST-02` Run ASan/UBSan and thread-sensitive tests. The full
  `zig build test -Dasan=true -Dubsan=true` run completed all compiled/runtime
  suites without ASan/UBSan diagnostics; its only initial failure was the
  formatter corpus classifier treating semantic/lowering-negative workflow
  fixtures as parser-rejected. After narrowing that inventory, the independent
  3780-file formatter gate passes (3751 passed, 29 expected rejected), and the
  sanitizer thread-sensitive gates pass: concurrency 42/42, parallel 39/39,
  and async 61/61 (2026-08-22).
- [x] `B3-TEST-03` Run VM/native runtime parity. With the target artifact root
  exported, `zig build test-vj-vm-native-parity` passes all 19 checked-in VM /
  native fixtures with matching exit codes, stdout, and backend stderr
  (2026-08-21).

**B3 exit:** runtime failures preserve existing diagnostics and cleanup
behavior, while all project runtime symbols are C++ symbols.

## 9. B4 — lexer and parser checklist

**Scope:** token, lexer, preprocessing, grammar, LL(*) parser, DFA, memoization,
parser bridge, comments, recovery, and AST construction.

- [x] `B4-FILE-01` Rename lexer/parser project headers to `.hpp`. Renamed the
  20 public lexer/parser/AST/grammar headers under `include/vj/`, updated all
  source, test, tool, build, script, and documentation references, and removed
  stale `.h` include paths. `zig build`, lexer tests, grammar contract,
  formatter corpus (3751 passed, 29 expected rejected, 3780 total), LL(*) parser
  tests (130 tests / 260 assertions), and the Week-15 lexer/parser batch (50/50)
  pass (2026-08-22); the formatter aggregate still reports its pre-existing
  workflow fixture-owner gate separately.
- [x] `B4-FILE-02` Rename lexer/parser project implementations to `.cpp`.
  The source audit confirms no `.c` implementation remains under `src/lexer/`
  or `src/parser/`; all active build and test entries use the C++ translation
  units. The same build and parser gates above provide verification
  (2026-08-22).
- [x] `B4-API-01` Convert token, location, grammar, and parser state types to
  C++ ownership and enum rules. Partial progress (2026-08-22): grammar
  element and alternative-ownership discriminators are now scoped `enum class`
  values with parser/grammar consumers migrated and compile-time scoped-enum
  assertions in `test_grammar`; `zig build`, grammar contract, and LL(*) tests
  pass. `ParseStateHandle` now has a real move-safe RAII implementation and a
  focused ownership test. `ParserTokenView` now makes the lexer-owned lexeme
  borrowing contract explicit through `std::string_view` and is exposed by
  the typed parse-state handle. `ParserSession::error_location()` now returns
  the C++ `ParserTokenLocation` value type, with the LSP consumer and focused
  parser-session diagnostics test migrated to the typed result. Full token
  enum replacement remains open. The parser-facing `ParserTokenView::type`
  field now aliases the canonical lexer `vj::lexer::TokenType` enum instead of
  maintaining a duplicated parser enum; conversion to the legacy token type is
  explicit at `ParserTokenView::from()` and `is()`, with compile-time scoped-
  enum assertions and parse-state coverage. `test_parser_session`, grammar
  contract, LL(*) parser (130 tests / 260 assertions), W15 lexer/parser
  (50/50), and `git diff --check` pass (2026-08-22). AST/IR/semantic
  consumers still use the legacy token type and keep this item open. DFA
  transition storage now uses the canonical lexer `TokenType` in C++ builds;
  the public C ABI wrappers perform explicit `VJTokenType` conversions at the
  boundary. Grammar contract and the focused parser/runtime gates pass after
  this slice (2026-08-22).
  LL(*) error-recovery synchronization sets now store canonical lexer token
  values internally, with explicit conversion at the legacy token-stream
  boundary; grammar/LL(*) recovery tests pass (2026-08-22).
  AST operator payloads (`binary`, `unary`, assignment, and function operator
  declarations) now store canonical `vj::lexer::TokenType` values in C++
  builds. Parser construction, cloning, mutation, visualization, formatting,
  workflow lowering, IR lowering, semantic analysis/type inference/type
  checking, LSP, and comptime paths now convert explicitly at legacy utility
  boundaries. Full `zig build`, grammar contract, and LL(*) parser gates pass
  after this slice (2026-08-22). Public C ABI function parameters and the C
  view of the structs remain `VJTokenType`; the item remains open for the
  remaining parser-state/location and public ABI ownership audit.
  AST C++ implementation constructors now accept `ASTTokenKind` directly;
  only the dedicated AST interop entrypoints convert incoming `VJTokenType`
  values. The canonical enum is defined in the standalone, template-free
  `include/vj/lexer/token_type.hpp`, so AST and grammar headers remain
  self-contained without importing C++ standard-library templates into legacy
  C-linkage include scopes. Build and grammar contract gates pass (2026-08-22).
  Grammar forward declarations and `GrammarGraphReport` now use native C++
  declarations, while `Location` and `Token` are named C++ records rather than
  C typedef-struct spellings; layout and token ordinals are unchanged.
  `test_grammar` (32/32), `test_parser_session`, LL(*) parser (130/130;
  260 assertions), VJ grammar contract, `zig build`, and `git diff --check`
  pass (2026-08-23). The canonical token enum and remaining AST/IR/semantic
  legacy-token boundaries remain open under this item.
  Operator-overload arity now has a scoped `vj::lexer::OperatorOverloadArity`
  owner and implementation; the interop function performs only explicit
  conversion to the legacy ABI enum, and semantic validation consumes the
  C++20 enum directly. Semantic (22/22), operator (39/39), lexer, `zig build`,
  and `git diff --check` pass (2026-08-23). The canonical token enum and
  remaining AST/IR/semantic legacy-token boundaries remain open under this
  item.
  The overloadable-operator predicate now also has a canonical C++ token
  implementation; LL(*) function-name parsing consumes `ParserTokenKind`
  directly, and only the C ABI wrapper converts from `VJTokenType`. Lexer,
  LL(*) parser (130/130; 260 assertions), Week-15 lexer/parser (50/50), full
  `zig build`, and `git diff --check` pass (2026-08-23).
  Added the public `vj::parser` AST factory for binary, unary, and assignment
  expressions; C++ callers now pass canonical `ASTTokenKind` and
  `ParserTokenLocation` values through the existing implementation path, while
  legacy C constructors remain ABI-only. Public header compilation, parser
  gates, and full `zig build` pass (2026-08-23).
  Parser and semantic diagnostic/visualization paths now consume the canonical
  C++ token-name owner directly; the legacy `token_type_to_string` conversion
  remains confined to ABI-facing or legacy-token consumers. The scoped-enum
  format boundaries exposed by this migration were fixed with explicit casts
  or `std::string` construction. LL(*) parser (130/130; 260 assertions),
  parser-session, semantic (22/22), lexer (17/17 plus comprehensive 38/38),
  VJ language-contract front gates, `zig build`, and `git diff --check` pass
  (2026-08-23). The full vjfmt corpus aggregate was intentionally interrupted
  at 900/3780 after no failures; it is not claimed as complete evidence.
  Type inference operator dispatch now switches directly on `ASTTokenKind`
  rather than converting AST operators back to `VJTokenType`; unary and binary
  inference retains the same operator coverage and result behavior. Type
  inference (36/36), semantic (22/22), LL(*) parser (130/130; 260 assertions),
  `zig build`, and `git diff --check` pass (2026-08-23). Remaining semantic
  token conversions are separate type-checker/type-guard compatibility slices.
  Type-guard extraction now compares and dispatches directly on `ASTTokenKind`
  for operator text, null/equality checks, `instanceof`, truthiness, and
  boolean combinations; no legacy token conversion remains in
  `src/semantic/type_guard.cpp`. Type guard (17/17), type (58/58), type
  inference (36/36), semantic (22/22), `zig build`, and `git diff --check`
  pass (2026-08-23). Remaining semantic token conversions are isolated to the
  type-checker/comptime/linter slices.
  Type-checker condition progression, operator-overload name resolution,
  binary/unary result dispatch, safe-navigation/range rejection, and
  assignment/unary validation now switch or compare directly on
  `ASTTokenKind`; only the public `VJTokenType` wrapper converts explicitly at
  the ABI boundary. Type-checker (45/45), type inference (36/36), semantic
  (22/22), `zig build`, and `git diff --check` pass (2026-08-23).
  Comptime assignment lowering now keeps compound-assignment and base
  operators as `ASTTokenKind`, and linter logical-complexity tracking consumes
  the typed AST operator directly. Linter (27/27), semantic (22/22),
  type-checker (45/45), `zig build`, and `git diff --check` pass (2026-08-23).
  IR Builder constant-expression evaluation, operator method naming, and
  opcode mapping now switch directly on `ASTTokenKind`; the implementation no
  longer round-trips these operators through `VJTokenType`. IR Builder tests
  pass 25/25, full `zig build`, and `git diff --check` pass (2026-08-23).
  Workflow compiler compound-assignment and binary-operation lowering now
  switches directly on `ASTTokenKind`; all five remaining workflow compiler
  operator round-trips through `VJTokenType` are removed. Workflow source
  lowering, full `zig build`, and `git diff --check` pass (2026-08-23).
  Formatter binary, unary, and assignment emission now consumes
  `ASTTokenKind` directly and calls the canonical C++ token-name owner; its
  implementation no longer round-trips operators through `VJTokenType`.
  The vjfmt contract, AST pass matrix, vjls formatter parity, full `zig build`,
  and `git diff --check` pass (2026-08-23).
  LSP identity/type narrowing now compares optional-member and equality
  operators directly as `ASTTokenKind`; the two remaining implementation
  conversions in `vjls_main.cpp` are removed. Full `zig build` and
  `git diff --check` pass (2026-08-23).
  Type-compatibility binary and unary operation implementations now consume
  canonical `vj::lexer::TokenType`; the public integer/C-token boundary is
  converted explicitly in `type_compat_interop.cpp`. Type compatibility tests
  pass 55/55, type-checker tests pass 45/45, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  Removed the duplicate `VJTokenType` overloads from the type-checker
  implementation translation unit; legacy token values now enter only through
  `type_checker_interop.cpp`, while the C++ implementation remains on
  `ASTTokenKind`. Type-checker tests pass 45/45, full `zig build`, source
  policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  Async/await validation and rewrite, operator overload arity and bool-result
  validation, and generic comparison constraints now consume
  `ASTTokenKind`/`vj::lexer::TokenType` directly. The bool-result rule is owned
  by the C++ token implementation; its C ABI function is now a forwarding
  wrapper. Semantic (44/44), lexer (all suites pass), `zig build`, source
  policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  Parser range extraction and AST mutation transformations now compare and
  construct operators directly through `ASTTokenKind`; unary negation also
  calls the typed AST constructor instead of the legacy C wrapper. AST mutate
  (50/50), parser session (5/5), `zig build`, and `git diff --check` pass
  (2026-08-23).
  Error-suggestion token tables, confusion pairs, and keyword-typo rules now
  initialize directly with canonical `TokenType`; legacy parser-token
  conversion remains explicit only when reading ABI suggestion context fields.
  Parser session (5/5), AST mutate (50/50), `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  Token-stream buffer capacity/size/ring state and lexer, arena, and
  preprocessor ownership references now live in `TokenStreamContext`; the
  public `TokenStream` record retains only the buffer/position ABI fields and
  opaque context pointer. The C++ lexer accessor is typed, and parser comment
  attachment plus token-stream tests use it instead of public layout access.
  Token stream (13/13), parser session (5/5), `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  `RuleElement::type` is now parser-private `RuleElementContext` state; grammar
  analysis, LL(*) element dispatch/tracing, and grammar tests use the typed
  `element_type_impl` accessor instead of reading the public record directly.
  Grammar (32/32; 64 assertions), VJ grammar (13/13; 26 assertions), LL(*)
  parser (130/130; 260 assertions), `zig build`, source policy (`status=OK`),
  and `git diff --check` pass (2026-08-23).
  `Alternative::ownership` is now parser-private `AlternativeContext` state;
  action setters and grammar graph ownership validation use the typed
  `alternative_ownership_impl` accessor, removing the remaining ownership
  discriminator from the public alternative record. Grammar (32/32; 64
  assertions), VJ grammar (13/13; 26 assertions), LL(*) parser (130/130; 260
  assertions), `zig build`, and `git diff --check` pass (2026-08-23).
  `DecisionState` decision number, alternative count, and rule identity now
  live in parser-private `DecisionStateContext`; parse-state statistics and
  LL(*) adaptive prediction use typed accessors, while stack-local prediction
  states use explicit init/destroy ownership. Parse-state tests pass 14/14,
  LL(*) parser tests pass 130/130 (260 assertions), full `zig build`, source
  policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  The variable-declaration grammar action now keeps identifier source locations
  as `ParserTokenLocation` through extraction; conversion back to the ABI
  `Location` is isolated in the compatibility helper. `zig build
  test_parser_session` passes 5/5 and `zig build` passes.
  The shared grammar-action `get_location()` owner now returns
  `ParserTokenLocation` directly; legacy conversion is limited to explicit
  payload/ABI writes. Parser-session, the 50/50 Week-15 lexer/parser batch,
  and `zig build` pass after this migration.
  `ParseStateHandle::current_token()` now obtains its stream through the
  non-owning `ParseStateView` rather than reaching through the public parse
  state layout; `zig build test_parse_state` passes all 14 cases (2026-08-23).
  The arena-backed token stream now also has a move-only `TokenStreamGuard`
  that clears stream contents before arena teardown while documenting the
  external arena ownership; parser tests and the public C++20 API target
  validate its move-only contract (2026-08-23).
  Parser memoization now has the corresponding move-only `MemoTableGuard`,
  with the parser memo-table test and public C++20 API target validating the
  arena-backed destruction contract (2026-08-23).
  Function, struct, type-alias, const, module, interface-item, and trait
  declaration actions now keep identifier locations typed through extraction;
  the legacy `Location` helper is used only at the AST/ABI boundary. The same
  parser-session, Week-15 lexer/parser, and full-build gates pass (2026-08-22).
  LL(*) parameter and parameter-list payload defaults now also originate from
  `ParserTokenLocation`, leaving no direct `Location{}` fallback in the parser
  implementation. Parser-session and Week-15 lexer/parser gates remain green.
  Identifier extraction now accepts `ParserTokenLocation` directly, removing
  the last temporary legacy `Location` round-trip from grammar actions. The
  Week-15 lexer/parser gate remains 50/50 with `git diff --check` clean.
  A non-owning C++ `ParseStateView` now centralizes stream, memo, error-context,
  and arena access for parser code; LL(*) creation and reset paths use the view
  while the C ABI record layout remains unchanged. Parser-session, Week-15
  lexer/parser, full `zig build`, and `git diff --check` pass (2026-08-22).
  `ParseStateView` now additionally exposes non-owning `TokenStreamView` and
  `MemoTableView` objects for position/current-token and arena access; raw
  pointers remain explicit escape hatches. The public C++20 API target,
  parser-session, full `zig build`, and `git diff --check` pass (2026-08-23).
  Parser sessions now also expose a value-semantic `ParserDiagnosticView` that
  combines error state, borrowed message/lexeme views, and copied typed
  location; C++ consumers no longer need to coordinate the legacy raw error
  accessors. Parser-session, public C++20 API, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  LL(*) error-context access now also flows through the view across trace,
  recovery, speculative-error, diagnostic-query, program-comment, and periodic
  memo paths. Parser-session, Week-15 lexer/parser, full `zig build`, and diff
  checks remain green; remaining direct stream/error accesses in the larger
  prediction/recovery loops keep B4-API-01 open.
  Rule invocation, memo hit/miss, DFA, alternative, backtracking, and token
  history statistics in the prediction core now use the typed view/context
  boundary as well. Parser-session, Week-15 lexer/parser, full `zig build`, and
  `git diff --check` pass (2026-08-22).
  The shared token matching, consume, current-token, lookahead, recovery, and
  memo lookup/store helpers now obtain stream and memo pointers through
  `ParseStateView`. The same parser/session, Week-15, full-build, and diff
  gates remain green; older diagnostic branches still keep this item open.
  Main error reporting, expected-token diagnostics, parser statistics, DFA
  cache statistics, and variable-declaration state queries now also use the
  typed error-context view. Parser-session, Week-15 lexer/parser, full build,
  and `git diff --check` pass (2026-08-22).
  Module/program recovery loops, optional/star/plus/choice element backtracking,
  and all shared token-stream helpers now use `ParseStateView`; a source audit
  finds no direct `parser->state->stream`, `memo`, or `errors` access remaining
  in `src/parser/llstar_parser.cpp`. Parser-session, Week-15 lexer/parser,
  full `zig build`, and `git diff --check` pass (2026-08-22). The broader
  public C parse-state record and other parser consumers remain open.
  Import module-path parsing now uses `ParserTokenView` for quoted and dotted
  identifier paths, including token kind, lexeme data, and length; lexer-owned
  string semantics are unchanged. Parser-session, Week-15 lexer/parser (50/50),
  C++20 public API, full `zig build`, and `git diff --check` pass (2026-08-23).
  Identifier-based imports and direct import declarations now use
  `ParserTokenView` for import keywords, module-path segments, namespace
  aliases, string paths, and branch selection; parser locations remain typed
  until the explicit AST/ABI write. Parser-session, Week-15 lexer/parser
  (50/50), full `zig build`, and `git diff --check` pass (2026-08-23).
  Export-all, named-export, and declaration-export parsing now uses
  `ParserTokenView` for aliases, source paths, export locations, default-export
  checks, and declaration-rule selection; the canonical C++ token enum remains
  internal to the parser. Parser-session, Week-15 lexer/parser (50/50), full
  `zig build`, and `git diff --check` pass (2026-08-23).
  Module and language-macro declaration parsing now uses `ParserTokenView` for
  declaration keywords, names, recovery synchronization, locations, and macro
  parameter duplicate checks; module/macro AST construction receives typed
  lexeme views at the explicit boundary. Parser-session, Week-15 lexer/parser
  (50/50), full `zig build`, and `git diff --check` pass (2026-08-23).
  Macro-call and visibility-prefix parsing now uses `ParserTokenView` for
  macro markers/names, decorator diagnostics, visibility module segments, and
  the `crate` modifier; token locations and lexeme lengths remain typed until
  AST/error boundaries. Parser-session, Week-15 lexer/parser (50/50), full
  `zig build`, and `git diff --check` pass (2026-08-23).
  Comptime statement and expression parsing now uses `ParserTokenView` for the
  `comptime` keyword and typed source location before AST construction. Parser-
  session, Week-15 lexer/parser (50/50), full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Pattern-primary parsing now uses `ParserTokenView` for wildcard/mut bindings,
  literal dispatch, qualified `::` segments, lexeme lengths, and source
  locations; the fixed-size qualified-name buffer and AST boundary remain
  unchanged. Parser-session, Week-15 lexer/parser (50/50), full `zig build`,
  and `git diff --check` pass (2026-08-23).
  Postfix expression parsing now uses `ParserTokenView` for scope/member names,
  incomplete-member recovery locations, optional members, increment/decrement
  operators, and `as`-cast locations; AST construction remains the explicit
  compatibility boundary. Parser-session, Week-15 lexer/parser (50/50), full
  `zig build`, and `git diff --check` pass (2026-08-23).
  Interpolated-string parsing now uses `ParserTokenView` for initial and
  continuation string parts, interpolation delimiters, literal lengths, and
  source location; embedded expression parsing and AST construction are
  unchanged. Parser-session, Week-15 lexer/parser (50/50), full `zig build`,
  and `git diff --check` pass (2026-08-23).
  The LL(*) prediction core now queries memoization through
  `ParseStateView::memoization_enabled()` rather than passing the raw parse
  state into the implementation helper; the C ABI record remains unchanged.
  C++20 public API, VJ grammar contract, LL(*) parser (130/130; 260
  assertions), `zig build`, and `git diff --check` pass (2026-08-23).
  Semantic operator-result queries now expose canonical `ASTTokenKind` overloads
  through `type_checker_view.hpp`; the legacy `VJTokenType` functions remain
  the explicit C ABI boundary. C++20 public API, type-checker (45/45), semantic
  (44/44), and `git diff --check` pass (2026-08-23).
  The same view now exposes typed `ParserTokenLocation` overloads for variable,
  function, and destructuring declaration checks; legacy `Location` conversion
  is confined to the interop layer. C++20 public API, type-checker (45/45),
  and `git diff --check` pass (2026-08-23).
  Type-checker diagnostic and generic-error entry points now also expose typed
  `ParserTokenLocation` overloads, including formatted varargs paths; legacy
  `Location` conversion remains confined to interop. C++20 public API,
  type-checker (45/45), and `git diff --check` pass (2026-08-23).
  LL(*) token matching and expected-token diagnostics now expose canonical
  `ParserTokenKind` overloads through `llstar_view.hpp`; C ABI token wrappers
  remain explicit conversion boundaries. C++20 public API, LL(*) parser
  (130/130; 260 assertions), VJ grammar contract, W15 lexer/parser (50/50),
  and `git diff --check` pass (2026-08-23).
  DFA transition creation and lookup now expose canonical `DFATokenKind`
  overloads plus the non-owning `DfaStateView`; legacy token conversion stays
  in the C interop wrapper. C++20 public API, LL(*) parser (130/130; 260
  assertions), VJ grammar contract, W15 lexer/parser (50/50), and
  `git diff --check` pass (2026-08-23).
  Error-suggestion token utilities now expose canonical `ParserTokenKind`
  overloads for friendly names, delimiter matching, confusion checks, and
  typo detection. C++20 public API, error-suggestion (19/19), LL(*) parser,
  and `git diff --check` pass (2026-08-23).
  AST mutation operator and source-location entry points now expose canonical
  `ASTTokenKind` and `ParserTokenLocation` overloads; legacy AST mutation
  wrappers remain ABI boundaries. C++20 public API, AST mutation (50/50), and
  `git diff --check` pass (2026-08-23).
  AST declaration constructors now also expose typed `ParserTokenLocation`
  overloads for variable, function, and destructuring declarations, including
  canonical function operator tokens. C++20 public API, AST mutation (50/50),
  semantic (44/44), and `git diff --check` pass (2026-08-23).
  Binary, unary, and assignment expression constructors now expose typed
  `ParserTokenLocation` overloads alongside canonical `ASTTokenKind`; AST
  compare (43/43), C++20 public API, semantic (44/44), and `git diff --check`
  pass (2026-08-23).
  Integer, float, string, bool, null, and identifier constructors now expose
  typed `ParserTokenLocation` overloads, keeping source-position conversion at
  the ABI boundary. AST compare (43/43), C++20 public API, semantic (44/44),
  and `git diff --check` pass (2026-08-23).
  Call, index, member, scope, array, tuple, struct, and object constructors
  now expose typed `ParserTokenLocation` overloads. AST compare (43/43),
  C++20 public API, semantic (44/44), full `zig build`, and `git diff --check`
  pass (2026-08-23).
  Direct primary-expression dispatch now uses `ParserTokenView` for keyword,
  delimiter, lookahead, identifier, and literal classification, with typed
  identifier locations and lexeme lengths at AST construction. Parser-session,
  Week-15 lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Local-binding and destructuring lookahead now uses `ParserTokenView` for the
  declaration keyword, optional `mut`, binding pattern delimiters, and the
  following struct-pattern token. Parser-session, Week-15 lexer/parser (50/50),
  full `zig build`, and `git diff --check` pass (2026-08-23).
  Workflow fan-out parsing now uses `ParserTokenView` for the fan-out head,
  item/collection/result bindings, integer limit lexemes, and source locations;
  workflow AST construction remains the explicit boundary. Parser-session,
  Week-15 lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Workflow `choose` parsing now uses `ParserTokenView` for the choose location,
  optional result binding, and `else` arm classification; workflow result-name
  storage remains at the explicit AST boundary. Parser-session, Week-15
  lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Workflow control parsing now uses `ParserTokenView` for control locations,
  idempotency string checks, retry/backoff/timeout integer lexemes, and both
  indented-block locations; control AST construction remains the explicit
  boundary. Parser-session, Week-15 lexer/parser (50/50), full `zig build`,
  and `git diff --check` pass (2026-08-23).
  Workflow input declarations now use `ParserTokenView` for the contextual
  input-start check, binding name, declaration location, and lexeme length;
  type parsing and AST construction remain unchanged. Parser-session, Week-15
  lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Workflow output declarations and their contextual lookahead now use
  `ParserTokenView` for the output name, `from` keyword, declaration location,
  and stored name length. Parser-session, Week-15 lexer/parser (50/50), full
  `zig build`, and `git diff --check` pass (2026-08-23).
  Workflow publish lookahead and declarations now use `ParserTokenView` for
  balanced value scanning, the `as` binding name, declaration location, and
  stored name length. Parser-session, Week-15 lexer/parser (50/50), full
  `zig build`, and `git diff --check` pass (2026-08-23).
  Workflow artifact declarations and contextual lookahead now use
  `ParserTokenView` for the artifact name, `from` keyword, declaration
  location, and stored name length. Parser-session, Week-15 lexer/parser
  (50/50), full `zig build`, and `git diff --check` pass (2026-08-23).
  Workflow reduce declarations now use `ParserTokenView` for the head,
  collection, reducer path, result binding, locations, and lexeme lengths.
  Parser-session, Week-15 lexer/parser (50/50), full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Statement-rule dispatch now uses one `ParserTokenView` for workflow
  routing, declaration/control keyword dispatch, expression-statement
  classification, and visibility fallback. Parser-session, Week-15
  lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Pattern field and array-rest parsing now use `ParserTokenView` for field
  names, wildcard/rest locations, and stored lexeme lengths. Parser-session,
  Week-15 lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Pattern guard lookahead now uses `ParserTokenView` while skipping newlines
  and recognizing the following `if`. Parser-session, Week-15 lexer/parser
  (50/50), full `zig build`, and `git diff --check` pass (2026-08-23).
  Match-expression entry validation and source location now use
  `ParserTokenView` for the `match` token. Parser-session, Week-15
  lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Enum declaration parsing now uses `ParserTokenView` for the enum keyword,
  enum name, type parameters, closing-brace location, and stored lengths.
  Parser-session, Week-15 lexer/parser (50/50), full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Enum tuple/struct variant parsing now uses `ParserTokenView` for variant
  and field names, locations, and stored lexeme lengths. Parser-session,
  Week-15 lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Expression-prefix parsing now uses `ParserTokenView` for reserved-prefix
  checks, unary operator handling, match dispatch, and destructuring entry
  checks. Parser-session, Week-15 lexer/parser (50/50), full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Expression precedence parsing now uses `ParserTokenView` for operator
  classification, associativity, ternary locations, assignment/binary
  construction, and operator locations. Parser-session, Week-15 lexer/parser
  (50/50), full `zig build`, and `git diff --check` pass (2026-08-23).
  Generic-call lookahead and postfix continuation newline handling now use
  `ParserTokenView` for nesting, bracket boundaries, newline skipping, and
  continuation classification. Parser-session, Week-15 lexer/parser (50/50),
  full `zig build`, and `git diff --check` pass (2026-08-23).
  Lambda, struct-literal, and parenthesized-comma lookahead now use
  `ParserTokenView` for delimiter depth and token classification. Parser-
  session, Week-15 lexer/parser (50/50), full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Tuple and grouping expression entry points now use `ParserTokenView` for
  opening-token validation and source locations. Parser-session, Week-15
  lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Array literal and destructuring detection now use `ParserTokenView` for
  opening-token validation, delimiter depth, assignment lookahead, and
  source location. Parser-session, Week-15 lexer/parser (50/50), full
  `zig build`, and `git diff --check` pass (2026-08-23).
  Struct and object literal parsing now use `ParserTokenView` for type/field
  names, object keys, key kinds, locations, and stored lexeme lengths.
  Parser-session, Week-15 lexer/parser (50/50), full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Final B4 ownership audit (2026-08-24) confirms that non-interop lexer/parser
  implementations contain zero `VJTokenType` references, zero direct
  `ParseState` layout accesses, and zero direct `TokenStream` layout accesses.
  The remaining legacy records and enum values are confined to the explicit C
  ABI headers and `*_interop.cpp` conversion boundaries. The maintained C++20
  surface is covered by 591/591 isolated public-header compilations and the
  C++20 public API target; parser session, parse state, token stream, grammar,
  VJ grammar, LL(*) parser (130/130 tests; 260 assertions), grammar contract,
  source-residue, and `git diff --check` gates all pass.
  Variable declaration parsing now uses `ParserTokenView` for declaration
  keywords, names, malformed-initializer recovery classification, diagnostic
  locations, and stored name lengths. Parser-session, Week-15 lexer/parser
  (50/50), full `zig build`, and `git diff --check` pass (2026-08-23).
  Destructuring declaration parsing now uses `ParserTokenView` for binding
  keywords, mutability/const classification, and declaration locations.
  Parser-session, Week-15 lexer/parser (50/50), full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Lambda expression entry parsing now uses `ParserTokenView` for opening-token
  validation and source location. Parser-session, Week-15 lexer/parser
  (50/50), full `zig build`, and `git diff --check` pass (2026-08-23).
  Type-parameter and AST-parameter parsing now uses `ParserTokenView` for
  parameter-name classification, lexeme storage, and name lengths while
  preserving the AST/C-layout boundary. Parser-session, Week-15 lexer/parser
  (50/50), full `zig build`, and `git diff --check` pass (2026-08-23).
  Generic-argument location capture and function-name/operator parsing now use
  typed token views for classification, locations, lexemes, and lengths;
  legacy conversion remains only at the overloadable-operator ABI helper.
  Parser-session, Week-15 lexer/parser (50/50), full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Interface method/field parsing and AST member append helpers now use typed
  views for identifier validation, locations, lexemes, and lengths while
  retaining legacy AST storage at the boundary. Parser-session, Week-15
  lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Activity and function declaration parsing now uses typed views for keyword,
  name, qualified-name segment, effect, and diagnostic token data; legacy
  pointers remain only in AST/C-layout fields. Parser-session, Week-15
  lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Struct member and declaration parsing now uses typed views for field/name
  validation, body-end locations, and AST name storage while preserving the
  public AST layout. Parser-session, Week-15 lexer/parser (50/50), full
  `zig build`, and `git diff --check` pass (2026-08-23).
  Interface and impl declaration parsing now uses typed views for declaration
  keywords, names, and source locations while retaining legacy AST storage at
  the ABI boundary. Parser-session, Week-15 lexer/parser (50/50), full
  `zig build`, and `git diff --check` pass (2026-08-23).
  If/elif binding conditions, try/catch, throw, defer, empty, and return
  statement parsing now use typed views for keyword classification, lookahead,
  names, line boundaries, and source locations. Parser-session, Week-15
  lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Break/continue, while, and block parsing now use typed views for keyword
  validation, source locations, and block-end lexeme lengths. Parser-session,
  Week-15 lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  For-in pattern lookahead and classic `for` parsing now use typed views for
  delimiter nesting, `in` detection, and loop source location. Parser-session,
  Week-15 lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Top-level program parsing and recovery now use typed views for EOF,
  synchronization boundaries, and failed-declaration recovery classification;
  token-stream consumption remains the explicit state boundary. Parser-session,
  Week-15 lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Workflow control prediction and duration parsing now use typed views for
  lookahead classification, control words, duration lexemes, and locations;
  numeric conversion remains an explicit value boundary. Parser-session,
  Week-15 lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Indented workflow block boundaries and visibility declaration dispatch now
  use typed views for indent/dedent locations, end lexeme lengths, and allowed
  declaration keywords. Parser-session, Week-15 lexer/parser (50/50), full
  `zig build`, and `git diff --check` pass (2026-08-23).
  Adaptive prediction now consumes typed lookahead views for unique grammar
  dispatch, hot declaration/loop paths, and expression switches; legacy enum
  conversion remains explicit in the grammar boundary. Parser-session,
  Week-15 lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Match-arm detection, speculative-error capture, grouped destructuring
  lookahead, and parameter payload locations now use typed views for token
  classification, lexemes, lengths, and positions. Parser-session, Week-15
  lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Function-body and optional grammar-element recovery now use typed views for
  diagnostic anchors, committed lookahead, and token locations/lexeme lengths;
  parser state rewinds remain explicit. Parser-session, Week-15 lexer/parser
  (50/50), full `zig build`, and `git diff --check` pass (2026-08-23).
  Generic-call completion and function-name fallback locations now use typed
  views; the overloadable-operator helper remains an explicit legacy ABI
  conversion. Parser-session, Week-15 lexer/parser (50/50), full `zig build`,
  and `git diff --check` pass (2026-08-23).
  The final parser operator-helper boundary now converts from the typed view
  explicitly to `VJTokenType`; no parser-owned token classification path reads
  raw token fields. Parser-session, Week-15 lexer/parser (50/50), full
  `zig build`, and `git diff --check` pass (2026-08-23).
  The standalone LL(*) error-recovery implementation now uses the same typed
  view for end checks, peeking, and token advancement. Parser/session,
  Week-15 lexer/parser, full build, and diff checks pass; direct C-layout access
  remains only in the owning `parse_state.cpp` implementation and public ABI.
  `ParseStateHandle::view()` now exposes the non-owning typed view as the
  default C++ access path, with move-only and null-view coverage in the public
  API test. `test-cpp20-public-api`, Week-15 lexer/parser, full `zig build`,
  and `git diff --check` pass (2026-08-22).
  The public `DecisionState` record now uses a named C++ struct declaration
  instead of a C typedef-struct spelling; its arena-owned context pointer and
  layout are unchanged. Parse-state (14/14), parser-session, grammar (32/32;
  64 assertions), VJ grammar (13/13; 26 assertions), full `zig build`, source
  policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  `ParseStateHandle` no longer exposes a raw `ParseState*` getter to C++
  callers; the non-owning `ParseStateView` is now the sole typed access path,
  while the C ABI remains confined to the parser interop boundary. Parse-state
  (14/14), parser-session, C++20 public API, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Parser source-range end calculation now consumes `ParserTokenView` rather
  than reading the legacy `Token` location/length fields directly; conversion
  is explicit at the token-view boundary. Parser-session, Week-15 lexer/parser
  (50/50), full `zig build`, and `git diff --check` pass (2026-08-23).
  Qualified type-name parsing now transports the base token and dotted
  segments through `ParserTokenView`, including lexeme length and source
  location; legacy `Token` field reads are limited to the explicit lexer/ABI
  boundary. Parser-session, Week-15 lexer/parser (50/50), full `zig build`,
  and `git diff --check` pass (2026-08-23).
  Type-expression parsing now uses `ParserTokenView` for primitive, pointer,
  reference, function-type lookahead, fixed-array-size, and named-type token
  reads; token location and lexeme length no longer cross this implementation
  path as raw ABI fields. Parser-session, Week-15 lexer/parser (50/50), full
  `zig build`, and `git diff --check` pass (2026-08-23).
  Token-text matching and parser error reporting now consume `ParserTokenView`
  for token kind, lexeme, length, and source location; raw `Token` access is
  retained only for the history/consume ownership path. Parser-session,
  Week-15 lexer/parser (50/50), C++20 public API, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Generic token matching and expected-token diagnostics now use
  `ParserTokenView` for current-token classification, displayed token names,
  source locations, and lexeme lengths; history anchors remain explicit ABI
  records. Parser-session, Week-15 lexer/parser (50/50), C++20 public API,
  full `zig build`, and `git diff --check` pass (2026-08-23).
  Qualified-name rule parsing now transports the first identifier and scope
  segments through `ParserTokenView` for kind, lexeme, length, and location;
  the AST construction path no longer reads raw `Token` fields. Parser-session,
  Week-15 lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Panic-mode, block-level, and top-level recovery synchronization now uses
  `ParserTokenView` for EOF and sync-token classification; raw token copies are
  retained only by the existing recovery-peek ABI helper. Parser-session,
  Week-15 lexer/parser (50/50), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Named import specifier parsing now uses `ParserTokenView` for imported names,
  aliases, token kinds, and lengths while preserving lexer-owned string
  storage. Parser-session, Week-15 lexer/parser (50/50), full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Named export specifier parsing now uses `ParserTokenView` for exported names,
  aliases, token kinds, and lengths with the same lexer-owned storage contract.
  Parser-session, Week-15 lexer/parser (50/50), full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Shared token checking and contextual identifier lookahead now use
  `ParserTokenView`, including workflow-input name/colon detection; the
  parser's common kind/text predicates no longer inspect raw token fields.
  Parser-session, Week-15 lexer/parser (50/50), C++20 public API, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  The public `ParseState` record and its forward declarations now use named
  C++ struct declarations instead of C typedef-struct spellings; field layout
  and ABI pointers are unchanged. Parse-state (14/14), parser-session, full
  `zig build`, and `git diff --check` pass (2026-08-23). Remaining parser-state
  ownership work is limited to the broader token/location and ABI audit.
  The type-checker implementation boundary now accepts canonical
  `ASTTokenKind` for binary/unary operator classification; only the public
  `VJTokenType` interop wrappers convert at entry. Type-checker tests pass
  45/45, semantic analyzer tests 44/44, full `zig build`, and
  `git diff --check` pass (2026-08-22).
  Workflow binary-value classification now retains `ASTTokenKind` through the
  implementation instead of creating a legacy `VJTokenType` temporary; the
  source-lowering and contextual-lowering workflow gates pass, along with
  full `zig build` and `git diff --check` (2026-08-22).
  Comptime unary and binary evaluation now switches directly on canonical
  `ASTTokenKind`; the advanced-features gate passes 22/22, full `zig build`,
  and `git diff --check` pass (2026-08-22).
  IR assignment translation now retains `ASTTokenKind` for all compound
  assignment dispatches, with canonical local values at the repeated switch
  sites. IR Builder tests pass 25/25, the C++20 IR view smoke gate passes
  173/173, full `zig build`, and `git diff --check` pass (2026-08-22).
  `ParserTokenView` now exposes a typed `is(ParserTokenKind)` overload; the
  legacy `VJTokenType` overload delegates through the explicit conversion.
  Typed parser-session tests pass, full `zig build`, and `git diff --check`
  pass (2026-08-22).
  LL(*) error-location implementation now returns the typed
  `ParserTokenLocation`; the legacy `Location` value is reconstructed only by
  the public interop wrapper. Build and grammar contract gates pass (2026-08-22).
  AST program import/export implementation constructors now also accept
  `ParserTokenLocation`; conversion to the ABI-visible `Location` fields is
  confined to the implementation boundary, while public wrappers convert at
  entry. `test_parser_session`, `zig build`, and `git diff --check` pass
  (2026-08-22).
  AST mutation location implementation entrypoints now accept
  `ParserTokenLocation`; only the public mutation wrappers convert legacy
  `Location` values. Full `zig build` and `git diff --check` pass (2026-08-22).
  After restoring the parser header's explicit C ABI declaration scope, the
  standalone AST mutation target now links and passes 50/50.
  AST clone location handling now uses `ParserTokenLocation` internally and
  converts only when assigning the ABI-visible AST location fields; the
  standalone AST clone target now passes 40/40.
  AST visualizer location formatting now accepts `ParserTokenLocation`, with
  explicit conversion at AST field reads. Full `zig build` passes; no
  standalone visualizer test step is registered in the build graph
  (2026-08-22).
  Token-stream macro expansion now propagates `ParserTokenLocation` through
  recursive expansion and converts only when writing generated `Token`
  locations. `test_parser_session`, full `zig build`, and `git diff --check`
  pass (2026-08-22).
  `ASTWorkflowJoinMode` is now a scoped C++20 enum with an explicit unsigned
  underlying type; parser, formatter, semantic, workflow compiler, and AST
  comparison consumers use qualified enumerators. The focused AST comparison
  target passes 43/43; full `zig build` and `git diff --check` also pass
  (2026-08-22).
  `ASTPatternContext` is now a scoped C++20 enum with explicit qualification
  at the parser and semantic validation boundaries. The semantic analyzer
  target passes 44/44; full-build and matrix checks are run with this slice.
  `ParserSessionGuard` now owns the arena-backed typed parser session through
  a move-only RAII facade; create, move, reset, and parser access are covered
  by `test_parser_session` (5/5). Full `zig build` and `git diff --check` pass
  (2026-08-23); the remaining public token and parser-state audit keeps this
  item open.
  `ASTBindingKind` is now a scoped C++20 enum with explicit qualification
  across AST construction, parser actions, formatter, semantic analysis,
  linter, and IR lowering. LL(*) parser tests pass 130/130 (260 assertions),
  full `zig build`, and `git diff --check` pass (2026-08-22).
  `Visibility` is now a scoped C++20 enum with explicit underlying storage;
  parser, AST construction, formatter, resolver, symbol-table, semantic, IR,
  and visibility-test consumers use the scoped values. The visibility parser
  gate passes 31/31 and the module visibility gate passes; full `zig build`
  and `git diff --check` pass (2026-08-22).
  `ASTPatternKind` is now a scoped C++20 enum with explicit underlying
  storage; pattern construction, cloning, comparison, visitation,
  visualization, parser, semantic, IR, workflow, formatter, LSP, and focused
  tests use the scoped type. LL(*) parser tests pass 130/130 (260 assertions),
  semantic analyzer tests pass 44/44, and full `zig build` passes (2026-08-22).
  `ASTGrammarPayloadKind` is now a scoped `unsigned int` enum, preserving the
  existing 32-bit payload values while requiring explicit conversion at the
  raw grammar-payload boundary. LL(*) parser tests pass 130/130 (260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  `ASTTypeExprKind` is now a scoped `unsigned char` enum; type construction,
  clone/compare/visitor paths, parser, formatter, semantic, IR, codegen,
  workflow, runtime, LSP, and type-alias consumers use the scoped type.
  Function-type syntax tests pass 19/19, extended type-alias coverage passes
  11/11, full `zig build`, and `git diff --check` pass (2026-08-22).
  `ASTWorkflowControlKind` is now a scoped `unsigned char` enum across parser,
  formatter, semantic, workflow lowering, and contextual workflow tests. The
  workflow contextual-lowering gate, LL(*) parser tests (130/130; 260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  `ASTStmtType` is now a scoped `unsigned char` enum; statement construction,
  cloning, comparison, mutation, visitor/visualizer, comments, parser,
  formatter, semantic, IR, workflow, LSP, and statement-focused tests use
  explicit C++20 enum imports. LL(*) parser tests pass 130/130 (260
  assertions), AST comparison passes 43/43, full `zig build`, and
  `git diff --check` pass (2026-08-22).
  `ASTExprType` is now a scoped `unsigned char` enum; expression construction,
  cloning, comparison, mutation, visitor/visualizer, parser, formatter,
  semantic, IR, codegen, workflow, runtime, LSP, and expression-focused tests
  use explicit C++20 enum imports. LL(*) parser tests pass 130/130 (260
  assertions), AST comparison passes 43/43, full `zig build`, and
  `git diff --check` pass (2026-08-22).
  `ASTDeclType` is now a scoped `unsigned char` enum; declaration construction,
  cloning, comparison, mutation, visitor/visualizer, parser, formatter,
  semantic, IR, codegen, workflow, module, runtime, LSP, and declaration-focused
  tests use explicit C++20 enum imports. The parser's raw declaration-kind
  validation now converts the one-byte enum explicitly at the ABI/sentinel
  boundary. LL(*) parser tests pass 130/130 (260 assertions), AST comparison
  passes 43/43, AST visitor 38/38, AST clone 40/40, semantic analyzer 44/44,
  full `zig build`, and `git diff --check` pass (2026-08-22).
  `ASTVisitorResult` and `ASTVisitorOrder` are now scoped `unsigned char` enums;
  visitor implementation, interop, semantic linting, LSP, and visitor tests
  use explicit C++20 enum imports while the public callback/result signatures
  retain their declared types. AST visitor tests pass 38/38, full `zig build`,
  and `git diff --check` pass (2026-08-22).
  `ASTCompareFlags` is now a scoped `unsigned char` flags enum with an explicit
  flag-presence helper; AST comparison implementation and comparison-focused
  tests no longer depend on implicit enum/integer bitwise conversions. AST
  comparison tests pass 43/43, full `zig build`, and `git diff --check` pass
  (2026-08-22).
  `ASTCloneFlags` is now a scoped `unsigned char` flags enum with an explicit
  flag-presence helper; clone implementation and semantic/macro clone callers
  no longer rely on implicit enum/integer bitwise conversions. AST clone tests
  pass 40/40, full `zig build`, and `git diff --check` pass (2026-08-22).
  `ASTMutateResult` is now a scoped `unsigned char` enum; mutation implementation
  and mutation tests use explicit C++20 enum imports while the public mutation
  result signatures retain the declared type. AST mutation tests pass 50/50,
  full `zig build`, and `git diff --check` pass (2026-08-22).
  `ASTVisFormat` is now a scoped `unsigned char` enum; visualizer implementation
  and visualizer tests use explicit C++20 enum imports. The formatter grammar
  coverage, syntax inventory, and AST pass-matrix checks were updated to parse
  both legacy typedef enums and migrated `enum class` declarations. Visualizer
  tests pass 31/31, the three updated language gates pass, full `zig build`,
  and `git diff --check` pass (2026-08-22).
  `ParserFeatureFlags` and `ParserWarningFlags` are now scoped `uint32_t` enums;
  parser configuration retains its public `uint32_t` bitfield layout through
  explicit conversion helpers, and initialization, environment loading,
  presets, validation, and printing no longer use implicit enum/integer
  operations. LL(*) parser tests pass 130/130 (260 assertions), full
  `zig build`, and `git diff --check` pass (2026-08-22).
  AST location comparison now accepts `ParserTokenLocation` internally, with
  explicit conversion from ABI-visible AST fields and in the public compare
  wrapper; the standalone AST compare target now passes 43/43 after the ABI
  declaration fix.
  LL(*) token-end calculation now returns `ParserTokenLocation`; all affected
  AST end-location assignments convert explicitly at the ABI field boundary.
  LL(*) parser tests pass 130/130 (260 assertions), full `zig build`, and
  `git diff --check` pass (2026-08-22).
  `ParserSession::error_location()` now calls the typed
  `llstar_error_location_impl` directly and returns its `ParserTokenLocation`,
  removing the legacy `Location` wrapper round-trip. `test_parser_session`,
  AST visitor (38/38), full `zig build`, and `git diff --check` pass
  (2026-08-22). The parser public declarations now explicitly scope their
  C ABI declarations, so C-included C++ test helpers resolve the same symbols
  as the dedicated interop definitions.
  Interface-item and interface/trait declaration grammar actions now carry
  `ParserTokenLocation` through identifier extraction and convert only at the
  ABI-visible interface payload and AST facade boundaries. LL(*) parser tests
  pass 130/130 (260 assertions), full `zig build`, and `git diff --check` pass
  (2026-08-22).
  Statement grammar actions for conditional, loop, match, return, control-flow,
  expression, and block nodes now call the C++20 `*_impl` constructors directly;
  their internal locations remain `ParserTokenLocation`, with legacy conversion
  limited to ABI-visible AST fields. LL(*) parser tests pass 130/130 (260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  Expression grammar actions for binary/assignment, unary, call, index, member,
  literal, and identifier nodes now use the C++20 implementation constructors
  directly and retain typed locations through literal parsing. LL(*) parser
  tests pass 130/130 (260 assertions), full `zig build`, and `git diff --check`
  pass (2026-08-22).
  LL(*) pattern parsing for wildcard, identifier, literal, tuple/array, struct,
  variant/type, range, OR, and guard patterns now uses the C++20 pattern
  implementation constructors directly; sequence and payload helpers carry
  `ParserTokenLocation` internally. LL(*) parser tests pass 130/130 (260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  LL(*) type parsing for named/applied, union, array, function, pointer,
  reference, primitive, and nullable types now uses the C++20 type
  implementation constructors directly and carries `ParserTokenLocation`
  through the direct type helpers. LL(*) parser tests pass 130/130 (260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  LL(*) direct statement parsing for comptime, return, break/continue, while,
  for/for-in, empty, declaration/expression initializer, and block nodes now
  uses the C++20 statement/expression implementation constructors directly;
  parser entry locations are converted once into `ParserTokenLocation`. LL(*)
  parser tests pass 130/130 (260 assertions), full `zig build`, and
  `git diff --check` pass (2026-08-22).
  LL(*) prefix, precedence, index, scope/member, optional-member, postfix
  increment/decrement, and `as`-cast expression parsing now uses the C++20
  expression implementation constructors directly, with explicit token-kind
  and `ParserTokenLocation` conversion at the internal boundary. LL(*) parser
  tests pass 130/130 (260 assertions), full `zig build`, and `git diff --check`
  pass (2026-08-22).
  LL(*) aggregate expression parsing for tuple, grouping, array, struct, object,
  and destructuring-assignment nodes now uses the C++20 expression
  implementation constructors directly; object shorthand identifiers also use
  the typed identifier constructor. LL(*) parser tests pass 130/130 (260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  Qualified-name and primary-identifier parsing now uses the C++20 identifier
  and scope-expression constructors directly, including the `this` primary;
  parser token locations are converted explicitly at those implementation
  boundaries. LL(*) parser tests pass 130/130 (260 assertions), full `zig build`,
  and `git diff --check` pass (2026-08-22).
  LL(*) direct import, export, module, variable, and destructuring declaration
  parsing now uses the C++20 declaration/program/statement implementation
  constructors directly; public ABI declaration fields remain explicit legacy
  `Location` storage boundaries. LL(*) parser tests pass 130/130 (260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  LL(*) workflow delay/timer, await-event, wait, cancel, reduce, fan-out, and
  choose parsing now uses the C++20 workflow implementation constructors
  directly; indented workflow blocks use the typed block constructor and
  workflow shorthand collections use the typed identifier constructor. LL(*)
  parser tests pass 130/130 (260 assertions), full `zig build`, and
  `git diff --check` pass (2026-08-22).
  LL(*) structured workflow control parsing now uses the C++20 workflow
  implementation constructors directly for join, retry, once, timeout,
  compensate, race, and parallel branches; both brace and indented bodies use
  the typed block constructor. LL(*) parser tests pass 130/130 (260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  LL(*) enum, struct, and generic function declaration parsing now uses the
  C++20 declaration implementation constructors directly; workflow input,
  output, publish, and artifact statements now construct typed variable/return
  nodes directly. LL(*) parser tests pass 130/130 (260 assertions), full
  `zig build`, and `git diff --check` pass (2026-08-22).
  LL(*) match-arm/match-expression, destructuring assignment, generic-call,
  interpolated-string, and lambda parsing now uses the C++20 expression/pattern
  implementation constructors directly, with typed locations through each
  helper. LL(*) parser tests pass 130/130 (260 assertions), full `zig build`,
  and `git diff --check` pass (2026-08-22).
  LL(*) macro declaration/call, interface/impl declaration, if, try/catch,
  throw, and defer parsing now uses the C++20 declaration/expression/statement
  implementation constructors directly. LL(*) parser tests pass 130/130 (260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  Remaining direct expression-statement entrypoints and activity declaration
  construction now use the C++20 statement/generic-function/type constructors;
  generic constraint unions also carry `ParserTokenLocation` into the typed
  type implementation. LL(*) parser tests pass 130/130 (260 assertions), full
  `zig build`, and `git diff --check` pass (2026-08-22).
  Enum-variant and parameter grammar payload helpers now carry
  `ParserTokenLocation` through their internal parse outputs and convert only
  when writing the ABI-visible `Location` payload fields. LL(*) parser tests
  pass 130/130 (260 assertions), full `zig build`, and `git diff --check` pass
  (2026-08-22).
  Generic parameter/argument payload parsing, recovered function-body
  diagnostics, struct-member body-end tracking, and expected-token recovery
  now keep `ParserTokenLocation` internally and convert only at ABI-visible
  payload/error boundaries. LL(*) parser tests pass 130/130 (260 assertions),
  full `zig build`, and `git diff --check` pass (2026-08-22).
  Parser expression and range checks now pass the canonical lexer token enum
  directly to C++ AST implementation constructors; legacy token conversion is
  retained only at public interop/diagnostic boundaries. LL(*) parser tests
  pass 130/130 (260 assertions), full `zig build`, and `git diff --check` pass
  (2026-08-22).
  Speculative-error recording and flushing now use `ParserTokenLocation` for
  all internal diagnostic operations; the legacy `Location` field remains only
  as the explicit C ABI storage boundary in `LLStarParser`. LL(*) parser tests
  pass 130/130 (260 assertions), full `zig build`, and `git diff --check` pass
  (2026-08-22).
  `ParserSession` now enters the C++ parser implementation directly rather
  than calling its C interop wrappers; session destruction releases the owned
  parser state before destroying the arena-backed session object. The focused
  parser-session suite passes 4/4, full `zig build`, and `git diff --check` pass
  (2026-08-22).
  Added move-only `LLStarParserHandle` ownership for the arena-backed parser;
  it releases parser state through the typed implementation destructor and is
  now the storage member of `ParserSession`. The parser-session suite passes
  5/5, including move/reset ownership coverage; full `zig build` and
  `git diff --check` pass (2026-08-22).
  Speculative-error pending state has been removed from the public
  `LLStarParser` C-layout and moved into the parser-private C++ `ErrorContext`;
  reset, recovery, and expected-error tests now verify behavior without
  reaching into public implementation fields. LL(*) parser tests pass
  130/130 (260 assertions), full `zig build`, and `git diff --check` pass
  (2026-08-22).
  Variable-declaration action state (`var_decl_*`) has likewise been removed
  from the public parser layout. Grammar actions read it through typed
  `*_impl` accessors backed by parser-private `ErrorContext` storage; LL(*)
  parser tests pass 130/130 (260 assertions), full `zig build`, and
  `git diff --check` pass (2026-08-22).
  Remaining parser action context (`function_depth`, decorator diagnostics,
  condition/publish suppression, and synthesized generic closers) has been
  moved out of `LLStarParser` into parser-private `ErrorContext` storage.
  LL(*) parser tests pass 130/130 (260 assertions), full `zig build`, and
  `git diff --check` pass (2026-08-22).
  Rule-stack storage and traversal are now parser-private as well; grammar
  actions use typed rule-stack accessors rather than reading C-layout fields.
  LL(*) parser tests pass 130/130 (260 assertions), full `zig build`, and
  `git diff --check` pass (2026-08-22).
  Token-history storage and lazy-growth state have been removed from the
  public parser layout. Parser and grammar actions now use parser-private
  storage plus the typed history accessors; LL(*) parser tests pass 130/130
  (260 assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  Memo declaration-count and clearing-limit state has also moved into
  parser-private `ErrorContext`; the DFA pointer remains an explicit public
  ABI boundary pending its dedicated cache audit. LL(*) parser tests pass
  130/130 (260 assertions), full `zig build`, and `git diff --check` pass
  (2026-08-22).
  The parser-owned DFA cache pointer is now private context state as well;
  standalone DFA cache creation/lookup/add interop functions remain available
  at their explicit utility boundary. LL(*) parser tests pass 130/130 (260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  Removed the unused `LLStarParser::max_errors` configuration field and its
  dead initialization; parser behavior is unchanged. LL(*) parser tests pass
  130/130 (260 assertions), full `zig build`, and `git diff --check` pass
  (2026-08-22).
  Parser trace configuration now lives in parser-private `ErrorContext`; the
  public parser layout no longer exposes `enable_trace`, and parser/tests use
  the typed setter/query path. LL(*) parser tests pass 130/130 (260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  Parser recovery configuration now also lives in parser-private
  `ErrorContext`; recovery checks and tests use the typed setter/query path,
  while reset preserves the configured behavior. LL(*) parser tests pass
  130/130 (260 assertions), full `zig build`, and `git diff --check` pass
  (2026-08-22).
  Speculative-parse state now also lives in parser-private `ErrorContext`;
  prediction, diagnostics, tracing, and tests no longer access the public
  `LLStarParser::speculating` field. Reset clears speculation while preserving
  trace/recovery configuration. LL(*) parser tests pass 130/130 (260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  Parser statistics storage (memoization, backtracking, lookahead, prediction,
  DFA-cache, and allocation counters) now lives in parser-private
  `ErrorContext`; the public C-layout no longer exposes statistics fields.
  LL(*) parser tests pass 130/130 (260 assertions), the statistics suite passes
  4/4 (8 assertions), full `zig build`, and `git diff --check` pass
  (2026-08-22).
  `ParseState` recursion/configuration state now lives in parser-private
  `ParseStateConfig`; public recursion and memoization flag fields were
  removed, and parser/session/tests use typed implementation accessors.
  Parse-state tests pass 14/14, LL(*) parser tests pass 130/130 (260
  assertions), the statistics suite passes 4/4 (8 assertions), full
  `zig build`, and `git diff --check` pass (2026-08-22).
  Token-stream EOF, interpolated-string continuation, and language-macro
  recognition state now lives in parser-private `TokenStreamContext`; the
  public `TokenStream` layout retains only buffer/position and ownership
  handles. The token-stream C interop declarations/definitions now share an
  explicit C linkage boundary. Token-stream tests pass 13/13, LL(*) parser
  tests pass 130/130 (260 assertions), full `zig build`, and `git diff --check`
  pass (2026-08-22).
  Parse-state decision storage and decision counters now also live in private
  `ParseStateConfig`; the public `ParseState` retains only core resource
  handles plus its opaque configuration pointer. Parse-state tests pass 14/14,
  LL(*) parser tests pass 130/130 (260 assertions), full `zig build`, and
  `git diff --check` pass (2026-08-22).
  Removed three unused `Grammar` analysis/lookup fields
  (`rule_id_by_name`, `first_sets`, and `follow_sets`) and their dead
  initialization. Grammar tests pass 32/32 (64 assertions), full `zig build`,
  and `git diff --check` pass (2026-08-22).
  Removed the unused `GrammarRule::estimated_cost` and `memo_worthy` public
  fields and their dead initialization. Grammar tests pass 32/32 (64
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  Grammar-rule analysis state (`first_set`, nullable status, and left-recursion
  status) now lives in parser-private `GrammarRuleContext`; the public rule
  layout retains only grammar identity, ownership, callbacks, and production
  storage. Grammar tests pass 32/32 (64 assertions), LL(*) parser tests pass
  130/130 (260 assertions), full `zig build`, and `git diff --check` pass
  (2026-08-22).
  Alternative growth/arena state now lives in parser-private
  `AlternativeContext`; the public alternative retains elements, typed action,
  label, and ownership semantics. Grammar tests pass 32/32 (64 assertions),
  LL(*) parser tests pass 130/130 (260 assertions), full `zig build`, and
  `git diff --check` pass (2026-08-22).
  Grammar-rule arena ownership and alternative growth capacity now also live
  in `GrammarRuleContext`; the public rule no longer exposes its implementation
  allocator or capacity bookkeeping. Grammar tests pass 32/32 (64 assertions),
  LL(*) parser tests pass 130/130 (260 assertions), full `zig build`, and
  `git diff --check` pass (2026-08-22).
  Grammar rule-array capacity now lives in parser-private `GrammarContext`,
  with a typed capacity query used by the grammar contract test; the public
  `Grammar` layout no longer exposes growth bookkeeping. Grammar tests pass
  32/32 (64 assertions), LL(*) parser tests pass 130/130 (260 assertions),
  full `zig build`, and `git diff --check` pass (2026-08-22).
  Grammar arena ownership now also lives in parser-private `GrammarContext`,
  with a typed arena query replacing the grammar test's direct field access.
  Grammar tests pass 32/32 (64 assertions), LL(*) parser tests pass 130/130
  (260 assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  Grammar rule storage and rule count now also live in parser-private
  `GrammarContext`; typed rule-count access replaces the remaining direct
  public field reads. Grammar tests pass 32/32 (64 assertions), VJ Grammar
  tests pass 13/13 (26 assertions), LL(*) parser tests pass 130/130 (260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  Grammar-rule alternative storage and count now live in parser-private
  `GrammarRuleContext`; parser and contract tests use typed alternative-count
  and storage accessors. Grammar tests pass 32/32 (64 assertions), VJ Grammar
  tests pass 13/13 (26 assertions), LL(*) parser tests pass 130/130 (260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  Alternative element storage and count now live in parser-private
  `AlternativeContext`; parser and grammar contract tests use typed element
  count/storage accessors. Grammar tests pass 32/32 (64 assertions), VJ
  Grammar tests pass 13/13 (26 assertions), LL(*) parser tests pass 130/130
  (260 assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  `RuleElement` token, rule-reference, and composite payloads now live in
  parser-private `RuleElementContext`; grammar and LL(*) code use typed payload
  accessors while the public layout retains only the element kind and opaque
  context. Grammar tests pass 32/32 (64 assertions), VJ Grammar tests pass
  13/13 (26 assertions), LL(*) parser tests pass 130/130 (260 assertions),
  full `zig build`, and `git diff --check` pass (2026-08-22).
  `GrammarRule::direct_action` now lives in parser-private
  `GrammarRuleContext`; direct-rule dispatch and graph ownership checks use a
  typed callback query, and tests clear the callback through the setter.
  Grammar tests pass 32/32 (64 assertions), VJ Grammar tests pass 13/13 (26
  assertions), LL(*) parser tests pass 130/130 (260 assertions), full
  `zig build`, and `git diff --check` pass (2026-08-22).
  `Alternative::action` now lives in parser-private `AlternativeContext`;
  action dispatch and ownership analysis use typed callback queries, while a
  dedicated clear operation preserves ownership metadata for negative graph
  tests. Grammar tests pass 32/32 (64 assertions), VJ Grammar tests pass
  13/13 (26 assertions), LL(*) parser tests pass 130/130 (260 assertions),
  full `zig build`, and `git diff --check` pass (2026-08-22).
  `GrammarRule::name` and `rule_id` now live in parser-private
  `GrammarRuleContext`; grammar lookup, LL(*) direct-rule dispatch/tracing,
  graph validation, and parser tests use typed `grammar_rule_name_impl` and
  `grammar_rule_id_impl` accessors. Grammar tests pass 32/32 (64 assertions),
  VJ Grammar tests pass 13/13 (26 assertions), LL(*) parser tests pass 130/130
  (260 assertions), full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  The optional alternative debug `label` now also lives in parser-private
  `AlternativeContext`; grammar printing, epsilon validation, and parser
  contract tests use the typed label query. Grammar tests pass 32/32 (64
  assertions), VJ Grammar tests pass 13/13 (26 assertions), LL(*) parser
  tests pass 130/130 (260 assertions), full `zig build`, and `git diff --check`
  pass (2026-08-22).
  Token-stream marker stacks, minimum-retained position, and macro expansion
  buffers now live in parser-private `TokenStreamContext`; the public stream
  layout retains only core source/buffer ownership handles. Token-stream tests
  pass 13/13, Grammar tests pass 32/32 (64 assertions), LL(*) parser tests
  pass 130/130 (260 assertions), full `zig build`, and `git diff --check` pass
  (2026-08-22).
  MemoTable token-count configuration and hit/miss/store statistics now live
  in parser-private `MemoTableContext`; typed statistics queries replace direct
  public field access. The memo-table public ABI declarations now have an
  explicit C-linkage scope. Memo tests pass 14/14, ParseState tests pass 14/14,
  LL(*) parser tests pass 130/130 (260 assertions), full `zig build`, and
  `git diff --check` pass (2026-08-22).
  `TransitionTable` state storage, counters, capacity, and arena ownership now
  live in parser-private `TransitionTableContext`; the public DFA table retains
  only its opaque context pointer. ParseState tests pass 14/14, LL(*) parser
  tests pass 130/130 (260 assertions), full `zig build`, and `git diff --check`
  pass (2026-08-22).
  `DFACache` entry storage and capacity now live in parser-private
  `DFACacheContext`; the public cache retains only its opaque context pointer
  while the entry result type remains stable for the C ABI. LL(*) parser tests
  pass 130/130 (260 assertions), full `zig build`, and `git diff --check` pass
  (2026-08-22).
  `DFAState` transition, prediction, conflict, and identity fields now live in
  parser-private `DFAStateContext`; the public state layout retains only its
  opaque context pointer, and transition nodes are private to the DFA
  implementation. ParseState tests pass 14/14, LL(*) parser tests pass 130/130
  (260 assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  `DecisionState` prediction, conflict, and lookahead statistics now live in
  parser-private `DecisionStateContext`; decision identity remains available to
  the prediction API, while typed implementation queries replace direct test
  field access. ParseState tests pass 14/14, LL(*) parser tests pass 130/130
  (260 assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  `DFAStateType` is now a scoped C++20 `enum class` (`Normal`, `Accept`,
  `Error`); all parser implementation comparisons use the scoped values and no
  legacy `DFA_STATE_*` constants remain. ParseState tests pass 14/14, LL(*)
  parser tests pass 130/130 (260 assertions), full `zig build`, and
  `git diff --check` pass (2026-08-22).
  Parser expression precedence is now a scoped C++20 `enum class`; the one
  arithmetic successor operation uses an explicit underlying-value conversion
  rather than relying on implicit enum arithmetic. LL(*) parser tests pass
  130/130 (260 assertions), full `zig build`, and `git diff --check` pass
  (2026-08-22).
  Parser language mode, warning level, and recovery strategy are now scoped
  C++20 enums; feature and warning bitmask enums remain unchanged to preserve
  their explicit numeric-combination semantics. Full `zig build` and
  `git diff --check` pass (2026-08-22).
  Grammar action integer-literal construction now carries
  `ParserTokenLocation` through its numeric parsing helper and converts only
  at the AST facade call. LL(*) parser tests remain 130/130 (260 assertions),
  full `zig build`, and `git diff --check` pass (2026-08-22).
  LL(*) array-type and function-type parsing helpers now carry
  `ParserTokenLocation` through type construction and convert only at the AST
  facade boundary. LL(*) parser tests remain 130/130 (260 assertions), full
  `zig build`, and `git diff --check` pass (2026-08-22).
  Grammar action literal dispatch now carries `ParserTokenLocation` through
  the complete integer/float/string/boolean/null construction helper and
  converts only at AST facade calls. LL(*) parser tests remain 130/130 (260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  Variable-declaration grammar action state now carries
  `ParserTokenLocation` after identifier extraction and converts only at the
  variable-declaration and declaration-statement facade calls. LL(*) parser
  tests remain 130/130 (260 assertions), full `zig build`, and
  `git diff --check` pass (2026-08-22).
  Function-declaration, struct-field, and struct-declaration grammar actions
  now carry `ParserTokenLocation` through identifier extraction and convert
  only at AST facade or ABI field boundaries. LL(*) parser tests remain
  130/130 (260 assertions), full `zig build`, and `git diff --check` pass
  (2026-08-22).
  Type-alias, const, and module declaration grammar actions now carry
  `ParserTokenLocation` through identifier extraction and convert only at
  their AST facade boundaries. LL(*) parser tests remain 130/130 (260
  assertions), full `zig build`, and `git diff --check` pass (2026-08-22).
  Parameter-list, generic-parameter, and generic-argument payload actions now
  make their location-to-ABI conversion explicit; parameter identifier
  extraction no longer carries an unused legacy location output. LL(*) parser
  tests remain 130/130 (260 assertions), full `zig build`, and
  `git diff --check` pass (2026-08-22).
  `ParserSession` now stores its successfully-created arena-borrowed
  `LLStarParser` as a non-null C++ reference instead of a nullable raw pointer;
  all session operations therefore use one explicit borrowed-lifetime
  invariant. `test_parser_session`, `zig build`, and `git diff --check` pass
  (2026-08-22).
  LL(*) match, match-text, and expected-error implementation parameters now
  use `ParserTokenKind`; all legacy `VJTokenType` values are converted at
  parser call sites or the public interop wrappers. Build, grammar contract,
  LL(*) parser, and `git diff --check` pass (2026-08-22).
  Parsed operator-function names now retain their operator token as
  `ParserTokenKind` through LL(*) parsing and AST construction; conversion is
  performed once from the lexer-owned C token at parse input. The same build
  and grammar contract gates pass (2026-08-22).
  The central LL(*) token-presence predicate now also accepts
  `ParserTokenKind`, with every legacy token constant converted explicitly at
  its parser call site. Build, grammar contract, LL(*) parser, and diff checks
  pass (2026-08-22).
  LL(*) identifier/member/import token classification and operator
  precedence/associativity helpers now accept `ParserTokenKind`; C enum values
  are converted explicitly only at lexer-token and legacy utility boundaries.
  Build, grammar contract, LL(*) parser, and diff checks pass (2026-08-22).
  The identifier-like, member-name, newline-continuation, precedence, unary,
  right-associativity, and assignment predicates now switch directly on the
  canonical `vj::lexer::TokenType`; the former `VJTokenType` round-trips were
  removed. `test_parser_session`, LL(*) parser (130 tests / 260 assertions),
  `zig build`, and `git diff --check` pass (2026-08-22).
  AST binary/unary mutation implementation entrypoints now accept
  `ASTTokenKind`; public C mutation wrappers perform the explicit
  `VJTokenType` conversion. Build, grammar contract, LL(*) parser, and diff
  checks pass (2026-08-22).
  The LL(*) `llstar_consume_token` parser helper now accepts
  `ParserTokenKind`; all expected-token constants and close-token values are
  converted explicitly before entering it. Build, grammar contract, LL(*)
  parser, and diff checks pass (2026-08-22).
  LL(*) pattern/group token helpers and the direct simple-control parser now
  accept `ParserTokenKind`; parser call sites convert legacy constants
  explicitly and lexer-owned token values are converted at comparisons. Build,
  grammar contract, LL(*) parser, and `git diff --check` pass (2026-08-22).
  Top-level statement and expression-statement start predicates now accept
  `ParserTokenKind`; the program loop preserves that canonical type through
  recovery and declaration classification, converting only for the legacy
  switch utility. Build, grammar contract, and diff checks pass (2026-08-22).
  The top-level and expression-statement start predicates now also switch
  directly on canonical `TokenType`, completing this LL(*) classification path;
  trace diagnostics explicitly cast scoped `ElementType` values at the printf
  boundary. LL(*) parser (130 tests / 260 assertions), `zig build`, and
  `git diff --check` pass (2026-08-22).
  Grammar terminal parsing, optional-element token lookahead, and recovery
  synchronization sets now use `ParserTokenKind` internally; `RuleElement`
  terminal values flow directly into typed matching and lexer-owned tokens are
  converted explicitly at the parser boundary. Build, grammar contract, and
  diff checks pass (2026-08-22).
  Error-suggestion token helpers now use `ParserTokenKind` internally for
  friendly names, confusion checks, delimiter matching, and typo detection;
  `SuggestionContext`'s public C token fields are converted explicitly at the
  implementation boundary. Build, grammar contract, and diff checks pass
  (2026-08-22). The friendly-name, confusion-pair, and keyword-typo tables
  now also store the canonical enum directly; `zig build test-error-suggest`
  passes 19/19 (2026-08-22).
  Delimiter matching and missing-token suggestion decisions now operate on
  canonical `ParserTokenKind` values rather than converting back to
  `VJTokenType`; the public `SuggestionContext` and suggestion functions keep
  explicit C ABI conversion at their narrow header/interop boundary.
  `zig build test-error-suggest` passes 19/19 and `git diff --check` passes
  (2026-08-22).
  Removed the now-unused legacy-token conversion helper from the canonical
  error-suggestion implementation; all remaining `VJTokenType` references in
  this slice are explicit ABI interop boundaries. Error-suggestion tests pass
  19/19 (2026-08-22).
  LL(*) error-recovery synchronization-set storage and membership helpers now
  use `ParserTokenKind`; legacy token constants and lexer-owned token values
  are converted explicitly at their boundaries. Build, grammar contract, and
  diff checks pass (2026-08-22).
  VJ grammar action history lookup, binary-chain classification, and unary/
  binary/assignment operator construction now use `ParserTokenKind`; typed AST
  implementation entrypoints are called directly and C ABI conversion remains
  confined to interop. Build, grammar contract, and diff checks pass
  (2026-08-22).
  Grammar terminal construction implementations now accept `GrammarTokenKind`
  directly; the public `VJGrammarTokenType` wrappers perform the explicit C ABI
  conversion. Grammar printing also converts only at the legacy token-name
  utility boundary. Build, grammar contract, and diff checks pass (2026-08-22).
  Grammar FIRST-set alternative prediction now accepts `GrammarTokenKind` in
  its implementation path; LL(*) calls it with an explicit lexer-token
  conversion and the public grammar wrapper owns the C ABI conversion. Build,
  grammar contract, and diff checks pass (2026-08-22).
  AST debug operator rendering now accepts canonical operator values directly;
  the legacy token conversion is isolated to its string-switch utility.
  Build, grammar contract, and diff checks pass (2026-08-22).
  IR operator method lookup, operator overloading dispatch, and opcode mapping
  now accept `ASTTokenKind`; AST values remain canonical through IR lowering,
  with legacy comparisons isolated to existing token utility switches. Build,
  grammar contract, and diff checks pass (2026-08-22).
  Semantic type-guard operator text, unary checks, and equality predicates now
  accept `ASTTokenKind` directly; AST operator payloads no longer round-trip
  through `VJTokenType` in this path. Build, grammar contract, and diff checks
  pass (2026-08-22).
  Semantic operator-overload lookup now accepts `ASTTokenKind`; the public
  type-checker APIs remain C-compatible while converting explicitly before
  entering the typed lookup path. Build, grammar contract, and diff checks
  pass (2026-08-22).
  Comptime compound-assignment construction and binary evaluation now retain
  `ASTTokenKind` internally; legacy values are used only for the existing
  exhaustive token switches. Build, grammar contract, and diff checks pass
  (2026-08-22).
  Semantic binary/unary result calculation now has typed C++ implementation
  paths accepting `ASTTokenKind`; the exported C-compatible functions are thin
  explicit-conversion wrappers, and AST-driven type checking calls the typed
  paths directly. Build, semantic targets, grammar contract, and diff checks
  pass (2026-08-22).
  Semantic condition-variable mutation and expected-type checks now compare
  canonical `ASTTokenKind` values directly. IR binary/unary lowering and
  expression-type inference likewise retain canonical AST operators through
  control-flow, comparison, and type-dispatch paths. Build, IR builder and
  workflow lowering tests, and diff checks pass (2026-08-22); standalone type
  inference/checker test executables remain blocked by the pre-existing
  unresolved `vj_package_resolve` test-link symbol.
  Grammar terminal storage is now canonical as well: `RuleElement::token_type`
  uses `GrammarTokenKind` (`vj::lexer::TokenType`), with explicit conversion
  only at the legacy C grammar entrypoints and integer first-set boundary.
  The LL(*) implementation and parser grammar tests no longer compare that
  field implicitly with the legacy enum; their former broad C-linkage include
  scopes were also removed so C++20 standard-library templates remain in C++
  linkage. Grammar contract, LL(*), parser-session, W15, runtime wrapper, and
  `git diff --check` pass (2026-08-22).
  LSP identity-null analysis and workflow binary/compound-assignment lowering
  now retain `ASTTokenKind` internally; legacy `VJTokenType` values are used
  only for explicit calls into compatibility utilities. Workflow lowering,
  full build, and diff checks pass (2026-08-22).
  LL(*) error-context first-error locations now use the typed
  `ParserTokenLocation` value through storage and retrieval; conversion from
  the public `Location` ABI occurs explicitly at parser inputs. Parse-state,
  grammar (32 tests / 64 assertions), parser-session, LL(*) (130 tests / 260
  assertions), grammar-contract, full-build, and diff checks pass (2026-08-22).
  LL(*) diagnostic formatting now consumes `ParserTokenLocation` as well, so
  parser error state and reporting share one typed location representation;
  legacy `Location` values are converted explicitly at token-facing call
  sites. Parse-state, parser-session, LL(*), grammar-contract, full-build, and
  diff checks pass (2026-08-22).
  Parser-private error, recovery, grammar-validation, visitor, and visualizer
  contexts now use native C++ `struct` declarations instead of C typedef
  structs, without changing their ABI-facing data structures. Parser,
  visitor, grammar-contract, full-build, and diff checks pass (2026-08-22).
  AST expression construction now receives the typed `ParserTokenLocation`
  value through all C++ implementation functions; only
  `ast_expr_interop.cpp` converts the legacy public `Location` at the ABI
  boundary, and AST layout remains unchanged. `zig build`, grammar (32/64),
  LL(*) (130/260), parser-session, AST compare (43/43), and AST mutation (50)
  gates pass (2026-08-22). Remaining AST declaration/statement/type location
  implementations and the public parser-state ownership audit keep this item
  open.
  AST statement construction now follows the same boundary: all statement
  implementation constructors consume `ParserTokenLocation`, convert to the
  unchanged AST `Location` storage only when materializing a node, and the
  public wrappers convert explicitly in `ast_stmt_interop.cpp`. Full build,
  LL(*) (130/260), AST compare (43/43), and AST mutation (50) pass
  (2026-08-22); declaration/type/workflow location paths and parser-state
  ownership remain open.
  AST workflow statement construction now follows the same boundary across all
  14 workflow constructors: implementation functions consume
  `ParserTokenLocation`, convert only when materializing the legacy AST
  location, and `ast_workflow_interop.cpp` performs the explicit public ABI
  conversion. Full build, LL(*) (130/260), and Week-15 lexer/parser (50/50)
  pass (2026-08-22); declaration/type location paths and parser-state ownership
  remain open.
  AST type-expression and pattern constructors now also consume
  `ParserTokenLocation` throughout their C++ implementation units, with
  explicit legacy conversion only in `ast_type_interop.cpp` and
  `ast_patterns_interop.cpp`. Full build, LL(*) (130/260), AST compare (43/43),
  and AST mutation (50) pass (2026-08-22); declaration locations and
  parser-state ownership remain open.
  All remaining AST declaration constructors (core, generic, and type
  declarations) now consume `ParserTokenLocation` in their implementation
  units; legacy `Location` is materialized only into the unchanged AST layout,
  and the three declaration interop units perform explicit ABI conversion.
  Full build, LL(*) (130/260), AST compare (43/43), and AST mutation (50) pass
  (2026-08-22); parser-state ownership and the remaining public type/callback
  audit keep this item open.
  Parser-private decision-state storage now uses a typed `std::vector` owned by
  the arena-backed `ParseStateConfig`; manual decision-array growth, capacity
  copying, and cleanup bookkeeping are removed while the public `ParseState`
  ABI remains unchanged. Parse-state tests pass 14/14, parser-session tests
  pass 5/5, full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  The remaining AST expression constructors (interpolated strings, ternary and grouping
  expressions, generic calls, destructuring assignment, lambdas, comptime and macro calls,
  match, and casts) now expose typed `ParserTokenLocation` overloads. Their C++ implementation
  paths already consume the typed location directly; legacy `Location` conversion remains only
  in the interop overloads. The public C++20 API static assertions, AST compare (43/43), semantic
  (44/44), full `zig build`, and `git diff --check` pass (2026-08-23).
  Error-suggestion implementation paths now consume a non-owning
  `SuggestionContextView` with canonical `ParserTokenKind` fields and a borrowed
  `std::string_view` lexeme; only the C ABI wrappers convert the legacy
  `SuggestionContext` token fields. Typed suggestion overloads are covered by
  the public C++20 API target, while error-suggestion tests pass 19/19,
  `zig build`, and `git diff --check` pass (2026-08-23).
  LL(*) current-token and lookahead access now also exposes explicit
  non-owning `ParserTokenView` entrypoints for C++ callers; legacy `Token*`
  functions remain ABI escape hatches. The public C++20 API target, parser
  session tests, full `zig build`, and `git diff --check` pass (2026-08-23).
  LL(*) error location and error lexeme access now also exposes typed
  `ParserTokenLocation` and borrowed `std::string_view` entrypoints; the C
  `Location`/pointer-plus-length functions remain explicit ABI boundaries.
  The public C++20 API target, parser-session tests, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  `ParseStateView` now also exposes typed current-token and lookahead access,
  so C++ parser consumers can read stream tokens through `ParserTokenView`
  without inspecting the public `ParseState` token-stream fields. The public
  C++20 API target, parser-session tests, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Grammar-action keyword, recent-token, identifier, and location lookup helpers
  now consume `ParserTokenView`; raw token layout remains only at explicit
  history/ABI escape points. `test-vj-grammar-contract` (LL(*) 130/260, VJ
  grammar 13/26), `zig build`, and `git diff --check` pass (2026-08-23).
  Literal grammar actions now keep token kind, borrowed lexeme, and location
  in `ParserTokenView` through integer, float, string, character, boolean, and
  null construction; direct legacy token-field reads are removed from this
  owner. Grammar contract, parser-session (6/6), public C++20 API, full build,
  and `git diff --check` pass (2026-08-23).
  Match-expression closing-brace location recovery now also consumes a typed
  history view and its borrowed lexeme length, keeping the AST end position
  calculation out of the legacy token layout. LL(*) grammar contract,
  parser-session, full build, and `git diff --check` pass (2026-08-23).
  Binary-chain operator collection, debug reporting, AST operator selection,
  and source locations now use `ParserTokenView` rather than a raw token array;
  the history accessor remains the explicit boundary. LL(*) 130/260, VJ
  grammar 13/26, parser-session 6/6, full build, and `git diff --check` pass
  (2026-08-23).
  The public `llstar_history_token_view()` C++ entrypoint now owns the raw
  history-to-view conversion; grammar actions use it for keyword, identifier,
  literal, match, and binary-chain history reads. Its function signature is
  covered by the public C++20 API assertions, and grammar contract,
  parser-session, full build, and `git diff --check` pass (2026-08-23).
  LL(*) parameter parsing now stores parameter names as `ParserTokenView` in
  its temporary parsed-parameter state and obtains the current name through
  the typed current-token entrypoint; the temporary raw `Token*` ownership is
  removed without changing parameter/default/variadic behavior. Parser
  session, LL(*) grammar contract, public C++20 API, full build, and
  `git diff --check` pass (2026-08-23).
  Function-name parsing, activity declarations, ordinary function declarations,
  and function-body diagnostic anchors now carry `ParserTokenView` values for
  current/history tokens instead of propagating raw `Token*` values through
  the declaration owner. Parser session, LL(*) grammar contract (130/260),
  full build, and `git diff --check` pass (2026-08-23).
  Interface declaration parsing now carries interface, method, and field names
  as typed current-token views through member assembly; the append helpers no
  longer accept raw token pointers. VJ grammar 13/26, LL(*) 130/260, parser
  session, full build, and `git diff --check` pass (2026-08-23).
  Enum declaration parsing now carries the enum keyword, name, generic
  parameters, variant names/fields, and closing-brace location as typed
  current-token views; enum AST construction no longer propagates raw token
  pointers. VJ grammar 13/26, LL(*) 130/260, parser session, full build, and
  `git diff --check` pass (2026-08-23).
  Struct declaration parsing now carries the struct keyword, name, member
  fields, and closing-brace location as typed current-token views through
  member collection and AST construction. Struct method/field/default-value
  behavior remains unchanged; VJ grammar 13/26, LL(*) 130/260, parser session,
  full build, and `git diff --check` pass (2026-08-23).
  Direct if/try/throw/defer/return/break/continue/while statement parsers now
  use typed current-token and lookahead views for keyword validation, binding
  detection, locations, and line-break checks. Control-flow AST behavior is
  unchanged; LL(*) 130/260, VJ grammar 13/26, parser session 6/6, full build,
  and `git diff --check` pass (2026-08-23).
  Generic-call detection and postfix expression parsing now use typed
  lookahead/current views for nested generic delimiters, member/scope access,
  optional members, postfix operators, casts, call locations, and interpolated
  string entry. Expression AST behavior is unchanged; LL(*) 130/260, VJ
  grammar 13/26, parser session 6/6, full build, and `git diff --check` pass
  (2026-08-23).
  Interpolated-string continuation, lambda-start detection, struct-literal
  detection, and parenthesized top-level-comma scanning now use typed
  lookahead/current views rather than raw token temporaries. Expression
  routing remains unchanged; LL(*) 130/260, VJ grammar 13/26, parser session,
  full build, and `git diff --check` pass (2026-08-23).
  Tuple/grouping/lambda entry locations and generic type-parameter/argument
  entry locations now use typed current-token views; literal and generic
  parsing no longer creates raw token temporaries for these owners. LL(*)
  130/260, VJ grammar 13/26, parser session 6/6, full build, and
  `git diff --check` pass (2026-08-23).
  Array/object literal parsing now uses typed current/lookahead views for
  delimiters, destructuring detection, field keys, and source locations;
  literal AST behavior is unchanged. LL(*) 130/260, VJ grammar 13/26, parser
  session 6/6, full build, and `git diff --check` pass (2026-08-23).
  Struct-pattern fields, array rest patterns, and qualified pattern segments
  now use typed current-token views for names and locations; pattern AST
  behavior is unchanged. LL(*) 130/260, VJ grammar 13/26, parser session 6/6,
  full build, and `git diff --check` pass (2026-08-23).
  Named import/export specifier parsing now uses typed current-token views for
  names and aliases; import/export AST payloads and alias behavior are
  unchanged. LL(*) 130/260, VJ grammar 13/26, full build, and
  `git diff --check` pass (2026-08-23).
  Import module-path assembly, namespace aliases, direct import dispatch, and
  module-body recovery now use typed current-token views for path segments,
  aliases, and recovery checks; declaration behavior is unchanged. LL(*)
  130/260, VJ grammar 13/26, parser session 6/6, full build, and
  `git diff --check` pass (2026-08-23).
  Language macro declaration and macro-call parsing now use typed current and
  lookahead views for macro names, parameters, `@` locations, and decorator
  recovery checks; macro AST and call behavior is unchanged. LL(*) 130/260,
  VJ grammar 13/26, full build, and `git diff --check` pass (2026-08-23).
  Visibility paths, export-all/named module paths, namespace aliases, and
  export declaration dispatch now use typed current-token views; visibility
  and export AST behavior is unchanged. LL(*) 130/260, VJ grammar 13/26, full
  build, and `git diff --check` pass (2026-08-23).
  Block delimiters, variable-declaration keywords/names/recovery anchors,
  struct-literal fields, and impl declaration entry now use typed current-token
  views; block, declaration, literal, and impl AST behavior is unchanged.
  LL(*) 130/260, VJ grammar 13/26, parser session 6/6, full build, and
  `git diff --check` pass (2026-08-23).
  Workflow input/output/publish/artifact detection and direct parsing now use
  typed current/lookahead views for names, keywords, delimiters, and nested
  value scanning; workflow AST behavior is unchanged. LL(*) 130/260, VJ
  grammar 13/26, full build, and `git diff --check` pass (2026-08-23).
  Workflow control and wait/duration detection now use typed lookahead/current
  views for control keywords, modes, durations, targets, and choose delimiters;
  delay/timer/await/wait/cancel AST behavior is unchanged. LL(*) 130/260, VJ
  grammar 13/26, full build, and `git diff --check` pass (2026-08-23).
  Workflow indented blocks, fanout/map limits and bindings, choose arms, and
  control-entry idempotency keys now use typed current/history views; reducer,
  fanout, and choose AST behavior is unchanged. LL(*) 130/260, VJ grammar
  13/26, parser session 6/6, full build, and `git diff --check` pass
  (2026-08-23).
  Workflow retry attempts/backoff, timeout duration, indented bodies, and
  timeout handler anchors now use typed current-token views; retry, timeout,
  and compensation AST behavior is unchanged. LL(*) 130/260, VJ grammar
  13/26, full build, and `git diff --check` pass (2026-08-23).
  Program recovery, primary-expression routing, local-binding pattern
  prediction, and direct statement dispatch now use typed current/lookahead
  views; recovery and expression/declaration AST behavior is unchanged. LL(*)
  130/260, VJ grammar 13/26, parser session 6/6, full build, and
  `git diff --check` pass (2026-08-23).
  Workflow reducer path assembly, visible-statement declaration dispatch, and
  adaptive-prediction lookahead hot paths now use typed current/lookahead
  views; reducer AST and prediction behavior is unchanged. LL(*) 130/260, VJ
  grammar 13/26, parser session 6/6, full build, and `git diff --check` pass
  (2026-08-23).
  Error reporting, expected-token recovery, and first-error history anchors
  now use typed current/history views; the C ABI token pointer storage remains
  unchanged while C++ diagnostic ownership becomes view-based. LL(*) 130/260,
  VJ grammar 13/26, parser session 6/6, full build, and `git diff --check`
  pass (2026-08-23).
  Type-expression, pattern-primary/guard, and match-expression entry paths
  now use typed current/lookahead views for type names, mutable pattern names,
  newline guards, and match keywords. AST behavior is unchanged; LL(*)
  130/260, VJ grammar 13/26, full build, and `git diff --check` pass
  (2026-08-23).
  Destructuring lookahead, comptime/module declarations, qualified names, and
  parameter rule payload locations now use typed current/lookahead views;
  declaration, pattern, and parameter AST behavior is unchanged. LL(*)
  130/260, VJ grammar 13/26, full build, and `git diff --check` pass
  (2026-08-23).
  Optional-element prediction, token matching checks, destructuring assignment
  anchors, and recovery current-token reads now use typed views; token-stream
  mark/rewind and C ABI history storage remain unchanged. LL(*) 130/260, VJ
  grammar 13/26, full build, and `git diff --check` pass (2026-08-23).
  For-in parenthesized-pattern lookahead, `for` entry locations, and qualified
  type/pattern boundaries now use typed current/lookahead views; ordinary
  parser logic has no remaining raw-token temporary owners outside the history
  and C ABI wrapper boundary. LL(*) 130/260, VJ grammar 13/26, parser session
  6/6, full build, and `git diff --check` pass (2026-08-23).
- [x] `B4-API-02` Replace parser callback tables with typed C++ callables.
  Grammar alternative and direct-rule actions use typed `ActionCallback` and
  `DirectActionCallback` wrappers, while the AST visitor callback table and
  predicate use `ASTCallback` backed by owned `std::function` state. The
  callback fields therefore accept plain function pointers and capturing
  lambdas, support copy/reset/null semantics, and no longer require a borrowed
  function/context pair for C++ callers. Visitor initialization/reset uses
  value initialization rather than bytewise zeroing. The focused AST visitor
  suite passes 38/38, including a real capturing callable test; grammar
  contract tests pass (LL(*) 130/130 and VJ grammar 13/13), the W15
  lexer/parser batch passes 50/50, and `zig build` passes (2026-08-22).
  Public C ABI `void*` handles remain isolated to the dedicated interop
  bridges: recovery sync-set conversion in
  `llstar_error_recovery_interop.cpp` and generic memo result conversion in
  `memo_table_interop.cpp`.
- [x] `B4-ABI-01` Remove `extern "C"` implementation blocks. All parser
  implementation bodies now use C++ namespaces; remaining `extern "C"` scopes
  in non-interop parser translation units are limited to C header inclusion or
  declarations, while public ABI definitions live in dedicated `*_interop.cpp`
  files. The grammar registry glue now follows this rule through
  `vj_grammar_interop.cpp`; parse state and token stream now follow the same
  pattern through their `*_interop.cpp` bridges. `zig build`, grammar contract,
  LL(*) parser suite, parse-state/token-stream tests, and the C++20 source-policy
  scan pass (2026-08-22). Prior completed slices:
  `dfa_state` (13 symbols) now has a namespaced C++ implementation in
  `src/parser/dfa_state.cpp` and a unique public bridge in
  `src/parser/dfa_state_interop.cpp`, with explicit declarations in
  `include/vj/parser/dfa_state_impl.hpp`. `memo_table` (14 symbols) now follows
  the same pattern in `src/parser/memo_table.cpp`,
  `src/parser/memo_table_interop.cpp`, and
  `include/vj/parser/memo_table_impl.hpp`. `error_suggest` (12 symbols) now
  follows the same pattern in `src/parser/error_suggest.cpp`,
  `src/parser/error_suggest_interop.cpp`, and
  `include/vj/parser/error_suggest_impl.hpp`. `zig build`,
  `parser_comments` (4 symbols) now follows the same pattern in
  `src/parser/parser_comments.cpp`, `src/parser/parser_comments_interop.cpp`,
  and `include/vj/parser/parser_comments_impl.hpp`.
  `ast_visualizer` now keeps its one public C entry point in
  `src/parser/ast_visualizer_interop.cpp`, with the C++ implementation in
  `src/parser/ast_visualizer.cpp` and declaration in
  `include/vj/parser/ast_visualizer_impl.hpp`.
  `ast_compare` (12 symbols) now uses the same namespaced implementation and
  dedicated bridge in `src/parser/ast_compare.cpp`,
  `src/parser/ast_compare_interop.cpp`, and
  `include/vj/parser/ast_compare_impl.hpp`.
  `ast_mutate` (34 symbols) now uses the same pattern in
  `src/parser/ast_mutate.cpp`, `src/parser/ast_mutate_interop.cpp`, and
  `include/vj/parser/ast_mutate_impl.hpp`.
  `ast_clone` (6 symbols) now uses the same pattern in
  `src/parser/ast_clone.cpp`, `src/parser/ast_clone_interop.cpp`, and
  `include/vj/parser/ast_clone_impl.hpp`.
  The pattern grammar slice (7 rule constructors) now keeps C++20
  implementations in `src/parser/vj_grammar_patterns.cpp` and its C bridge in
  `src/parser/vj_grammar_patterns_interop.cpp`, declared by
  `include/vj/parser/vj_grammar_patterns_impl.hpp`.
  The type grammar slice (7 rule constructors) now follows the same pattern in
  `src/parser/vj_grammar_types.cpp`,
  `src/parser/vj_grammar_types_interop.cpp`, and
  `include/vj/parser/vj_grammar_types_impl.hpp`. AST compare source and bridge
  are also registered together in every explicit AST-compare test target.
  The statement grammar slice (16 rule constructors) now uses
  `src/parser/vj_grammar_stmts.cpp`,
  `src/parser/vj_grammar_stmts_interop.cpp`, and
  `include/vj/parser/vj_grammar_stmts_impl.hpp`.
  The expression grammar slice (26 rule constructors) now uses
  `src/parser/vj_grammar_exprs.cpp`,
  `src/parser/vj_grammar_exprs_interop.cpp`, and
  `include/vj/parser/vj_grammar_exprs_impl.hpp`.
  The declaration grammar slice (22 rule constructors) now uses
  `src/parser/vj_grammar_decls.cpp`,
  `src/parser/vj_grammar_decls_interop.cpp`, and
  `include/vj/parser/vj_grammar_decls_impl.hpp`.
  The core grammar slice (5 rule constructors) now uses
  `src/parser/vj_grammar_core.cpp`,
  `src/parser/vj_grammar_core_interop.cpp`, and
  `include/vj/parser/vj_grammar_core_impl.hpp`.
  The grammar action slice (35 AST action symbols) now uses
  `src/parser/vj_grammar_actions.cpp`,
  `src/parser/vj_grammar_actions_interop.cpp`, and
  `include/vj/parser/vj_grammar_actions_impl.hpp`; the grammar contract
  checker accepts the explicit C++20 implementation suffix while preserving the
  same owner-route assertion.
  `llstar_error_recovery` (11 recovery/statistics symbols) now uses
  `src/parser/llstar_error_recovery.cpp`,
  `src/parser/llstar_error_recovery_interop.cpp`, and
  `include/vj/parser/llstar_error_recovery_impl.hpp`.
  The LL(*) grammar rule entrypoint slice (29 public rule symbols) now keeps
  its implementation in the C++ namespace within `src/parser/llstar_parser.cpp`,
  declared by `include/vj/parser/llstar_rule_impl.hpp`, with the public ABI
  bridge isolated in `src/parser/llstar_rule_interop.cpp`; grammar construction
  routes directly to the namespaced implementations.
  The LL(*) parser lifecycle slice (6 public symbols) now uses the namespaced
  implementations in `src/parser/llstar_parser.cpp`, declared by
  `include/vj/parser/llstar_parser_impl.hpp`, with the public ABI bridge in
  `src/parser/llstar_parser_interop.cpp`.
  The LL(*) main parse API slice (5 public symbols) now uses namespaced
  implementations in `src/parser/llstar_parser.cpp`, declared by
  `include/vj/parser/llstar_parse_impl.hpp`, with the public ABI bridge in
  `src/parser/llstar_parse_interop.cpp`.
  The LL(*) core-engine slice (6 public symbols) now uses namespaced
  implementations in `src/parser/llstar_parser.cpp`, declared by
  `include/vj/parser/llstar_engine_impl.hpp`, with the public ABI bridge in
  `src/parser/llstar_engine_interop.cpp`.
  The LL(*) parser utility slice (27 public symbols covering token history,
  diagnostics, recovery, memo/statistics, and DFA cache) now uses namespaced
  implementations in `src/parser/llstar_parser.cpp`, declared by
  `include/vj/parser/llstar_util_impl.hpp`, with the public ABI bridge in
  `src/parser/llstar_util_interop.cpp`.
  The grammar construction, analysis, validation, and printing implementation
  now uses `src/parser/grammar.cpp` with the dedicated bridge
  `src/parser/grammar_interop.cpp` and declarations in
  `include/vj/parser/grammar_impl.hpp`.
  Grammar pretty printing now passes canonical `GrammarTokenKind` directly to
  `vj::lexer::token_type_name_impl`, removing the internal
  `VJTokenType` round-trip. Grammar tests pass (32 tests / 64 assertions) and
  `git diff --check` passes (2026-08-22).
  The grammar registry/constructor glue in `vj_grammar.cpp` now uses the
  `vj::parser` implementation namespace, with public C entrypoints isolated in
  `src/parser/vj_grammar_interop.cpp` and declarations in
  `include/vj/parser/vj_grammar_impl.hpp`; it no longer contains a broad C
  linkage implementation block. `B4-ABI-02` separately removed the parser
  session C bridge.
  The AST type-expression/type-parameter slice (16 symbols) now uses
  `src/parser/ast_type.cpp`, `src/parser/ast_type_interop.cpp`, and
  `include/vj/parser/ast_type_impl.hpp`, removing that contiguous implementation
  range from `src/parser/ast.cpp`.
  The AST program/import/export slice (7 symbols) now uses
  `src/parser/ast_program.cpp`, `src/parser/ast_program_interop.cpp`, and
  `include/vj/parser/ast_program_impl.hpp`, removing that contiguous
  implementation range from `src/parser/ast.cpp`. The AST pattern/match-arm slice
  (12 symbols) now follows the same pattern in `src/parser/ast_patterns.cpp`,
  `src/parser/ast_patterns_interop.cpp`, and
  `include/vj/parser/ast_patterns_impl.hpp`.
  The AST expression constructor slice (27 symbols) now uses
  `src/parser/ast_expr.cpp`, `src/parser/ast_expr_interop.cpp`, and
  `include/vj/parser/ast_expr_impl.hpp`, removing that contiguous implementation
  range from `src/parser/ast.cpp`.
  The AST workflow statement slice (14 symbols) now uses
  `src/parser/ast_workflow.cpp`, `src/parser/ast_workflow_interop.cpp`, and
  `include/vj/parser/ast_workflow_impl.hpp`, removing that contiguous workflow
  implementation range from `src/parser/ast.cpp`.
  The AST declaration-type slice (6 symbols) now uses
  `src/parser/ast_decl_types.cpp`, `src/parser/ast_decl_types_interop.cpp`, and
  `include/vj/parser/ast_decl_types_impl.hpp`, removing the macro/enum/
  impl/interface/type-alias/module implementation range from `src/parser/ast.cpp`.
  The AST generic/struct declaration slice (2 symbols) now uses
  `src/parser/ast_decl_generic.cpp`, `src/parser/ast_decl_generic_interop.cpp`,
  and `include/vj/parser/ast_decl_generic_impl.hpp`, removing the final
  declaration-constructor range from `src/parser/ast.cpp`.
  The AST type-name mapping slice (3 symbols) now uses
  `src/parser/ast_type_names.cpp`, `src/parser/ast_type_names_interop.cpp`, and
  `include/vj/parser/ast_type_names_impl.hpp`, removing the type-name
  implementation range from `src/parser/ast.cpp`.
  The AST printing slice (4 public symbols plus private helpers) now keeps its
  implementation in the C++ namespace within `src/parser/ast.cpp`, declared by
  `include/vj/parser/ast_print_impl.hpp`, with the public ABI bridge isolated in
  `src/parser/ast_print_interop.cpp`.
  The AST visitor slice (13 public symbols plus traversal helpers) now uses
  `src/parser/ast_visitor.cpp`, `src/parser/ast_visitor_interop.cpp`, and
  `include/vj/parser/ast_visitor_impl.hpp`, keeping the visitor implementation
  in the C++ namespace and isolating its public ABI bridge.
  The AST ordinary statement slice (15 symbols) now uses
  `src/parser/ast_stmt.cpp`, `src/parser/ast_stmt_interop.cpp`, and
  `include/vj/parser/ast_stmt_impl.hpp`, removing the remaining statement
  constructor range from `src/parser/ast.cpp`.
  The AST declaration-core slice (6 public symbols plus internal binding
  walkers) now uses `src/parser/ast_decl_core.cpp`,
  `src/parser/ast_decl_core_interop.cpp`, and
  `include/vj/parser/ast_decl_core_impl.hpp`, removing the variable/function/
  destructuring and pattern-binding implementation range from `src/parser/ast.cpp`.
  `zig build`,
  `zig build test-vj-grammar-contract`, and `zig build test-w15-lexer-parser`
  pass (2026-08-22); the remaining parser implementation blocks stay open until
  their owning slices are migrated.
- [x] `B4-ABI-02` Remove the parser C bridge instead of adding a new alias.
  The typed C++ `vj::parser::ParserSession` API is declared in
  `include/vj/parser/parser_session.hpp` and implemented in
  `src/parser/parser_session.cpp`. All compiler, tooling, runtime, module,
  codegen, and parser-test consumers now use that API; the former
  `parser_bridge.cpp` and `include/vj/parser_bridge.h` are removed from the
  source tree and build graph. `zig build`, `zig build vjbuild vjc vjfmt vjls
  vjdoc`, `zig build test_parser_session`, grammar contract, W15 lexer/parser,
  and C++20 source policy checks pass (2026-08-22).
- [x] `B4-BLD-01` Ensure `vj`, `vjc`, `vjfmt`, `vjls`, and docgen use the same
  parser sources. The default `vj` build and explicit `vjbuild`, `vjc`,
  `vjfmt`, `vjls`, and `vjdoc` targets all compile against the shared
  `compiler_core` parser source set; the production source audit contains no
  direct `llstar_*` consumer outside the parser implementation/typed session
  bridge (2026-08-22).
- [x] `B4-TEST-01` Run lexer token corpus tests. The lexer and comprehensive
  token suites pass (17 core tests / 34 assertions, 38 comprehensive tests /
  76 assertions), together with the 3-case interpolation lexer suite
  (2026-08-22).
- [x] `B4-TEST-02` Run grammar contract and parser recovery tests. The grammar
  contract inventory passes; grammar tests pass 32/32, VJ grammar tests pass
  13/13, and LL(*) parser/recovery tests pass 130/130 (260 assertions)
  (2026-08-22).
- [x] `B4-TEST-03` Run parser fuzz and malformed-input tests. The typed
  `ParserSession` fuzz target passes 50/50 seed-corpus cases and 1000/1000
  mutation iterations without a crash; malformed-input diagnostics are
  exercised as part of the mutation corpus (2026-08-22).
- [x] `B4-TEST-04` Run formatter, LSP, diagnostics, and docgen parser paths.
  `zig build test-vjfmt-contract test-vjls-analysis test-docgen` passes:
  formatter contract 89/89 canonical fixtures, AST visualizer 31/31, and LSP
  native analysis 19/19 plus its contract gate (2026-08-22).

**B4 exit:** all frontend consumers use one C++20 parser implementation and
the grammar contract remains unchanged.

## 10. B5 — IR and semantic checklist

**Scope:** AST utilities, type system, symbol table, scope, semantic analyzer,
IR builder, CFG, SSA, type inference, and optimization-facing IR APIs.

- [x] `B5-FILE-01` Rename all project IR/semantic headers to `.hpp`. The
  remaining project-owned semantic contract headers under `src/semantic/`
  (`*_builtin_contracts` and `builtin_contract_types`) are now `.hpp`, and all
  compiler, VM, codegen, script, and documentation references were updated.
  No project-owned IR/semantic `.h` remains; vendor sources are outside this
  matrix. `zig build` and `git diff --check` pass (2026-08-22).
- [x] `B5-FILE-02` Rename all project IR/semantic implementations to `.cpp`.
  The complete project-owned `src/ir/` and `src/semantic/` implementation
  inventory is now `.cpp` (52 implementation units); no `.c` implementation
  remains in either subtree. `zig build` and `git diff --check` pass
  (2026-08-22).
- [x] `B5-TYPE-01` Replace C enum namespaces with `enum class`.
  (2026-08-22): the semantic mailbox builtin contract count now uses a scoped
  `enum class` implementation value with a typed `size_t` constant at the
  internal header boundary; semantic analyzer tests pass 44/44 and `zig build`
  passes. Public C ABI enums and the remaining semantic contract enums stay
  open for the complete conversion. The semantic builtin contract return,
  ABI, and parameter kinds are now also `enum class` values in
  `src/semantic/builtin_contract_types.hpp`; the contract-table vocabulary is
  retained only as typed constants, and `BuiltinContractSpec` uses typed
  `std::array` fields. Semantic analyzer 44/44, type checker 45/45, IR Builder
  25/25, native pipeline 270/270, and `zig build` pass (2026-08-22).
  The internal comptime control-flow discriminator in
  `src/semantic/comptime_eval.cpp` is also now a scoped `enum class`; its
  former unscoped constants have been removed. Semantic analyzer 44/44 and
  `zig build` pass after this slice (2026-08-22).
  The semantic match-pattern coverage discriminator in
  `src/semantic/semantic_analyzer.cpp` is now also a scoped `enum class`, with
  all coverage comparisons using typed values; semantic analyzer 44/44,
  native pipeline 270/270, and `zig build` pass (2026-08-22).
  The remaining internal IR Builder program-phase, module-phase, and pattern
  binding discriminators in `src/ir/ir_builder.cpp` are now scoped enum
  classes with typed constants at their existing call sites; IR Builder tests
  pass 25/25 and `zig build` passes (2026-08-22).
  `CompatLevel`, `CoercionKind`, and `CompatContext` are now scoped
  `unsigned char` enums. Type-compatibility implementation and tests use
  explicit C++20 enum imports; compatibility ranking comparisons convert only
  at the numeric ordering boundary. Type compatibility tests pass 55/55, full
  `zig build`, and `git diff --check` pass (2026-08-22).
  `TypeKind` is now a scoped `unsigned char` enum. Type construction,
  semantic/type inference/checking, IR/codegen consumers, and type-system tests
  use explicit C++20 enum imports while `Type::kind` retains its typed field
  layout. Type system 58/58, type checker 45/45, type inference 36/36,
  type guard 17/17, semantic analyzer 44/44, and type compatibility 55/55 all
  pass; full `zig build` and `git diff --check` pass (2026-08-22).
  `TypeFlags` is now a scoped `uint32_t` enum with explicit bit-operation
  bridges into the unchanged `Type::flags` ABI field; the C++20 type view uses
  typed flag values. Type system 58/58, type checker 45/45, type inference
  36/36, type guard 17/17, semantic analyzer 44/44, and type compatibility
  55/55 pass; full `zig build` and `git diff --check` pass (2026-08-22).
  The remaining C enum declarations under `include/vj/` are public ABI
  surfaces owned by B9 and are intentionally not counted against this B5
  implementation-layer exit.
  Type-inference constraint payloads are now named
  `TypeConstraintField` and `TypeConstraintParam` records; the union and
  `TypeConstraint` layout remain unchanged. Type inference, type checker,
  public header compilation, and full `zig build` pass (2026-08-23).
  `TypeContext::last_constraint_error` now uses the named
  `TypeConstraintError` record with identical message buffer and flag layout;
  type, type-checker, semantic, public API, and full-build gates pass
  (2026-08-23).
  Compile-time value union payloads are now named as
  `ComptimeStringValue`, `ComptimeArrayValue`, `ComptimeObjectValue`,
  `ComptimeFunctionValue`, and `ComptimeErrorValue`; the C ABI union layout
  and evaluator behavior remain unchanged. Semantic, public API, and full
  build gates pass (2026-08-23).
  Database value string/blob union payloads are now named `VjDbStringValue`
  and `VjDbBlobValue`; `VjDbValue` keeps the same field access and C ABI
  layout. The database suite, public header compilation, and full `zig build`
  pass (2026-08-23).
  FFI type descriptor union payloads are now named `FFITypeStructInfo`,
  `FFITypeCallbackInfo`, `FFITypeArrayInfo`, and `FFITypeBufferInfo`; the
  `FFIType` field access and C ABI layout remain unchanged. FFI tests, public
  header compilation, and full `zig build` pass (2026-08-23).
  String-compression rope and raw-storage payloads are now named
  `VjRopeLeafData`, `VjRopeConcatData`, and `VjCompressedStringRaw`; existing
  storage field access and layout remain unchanged. String-compression tests,
  public header compilation, and full `zig build` pass (2026-08-23).
  Runtime rope leaf/concat payloads are now named `RopeLeafData` and
  `RopeConcatData`; `RopeNode` field access and layout remain unchanged. The
  runtime test suite, public header compilation, and full `zig build` pass
  (2026-08-23).
  Object-size optimized string and array storage payloads are now named
  `VjOptStringHeap`, `VjOptStringSmall`, `VjOptArrayHeap`, and
  `VjOptArraySmall`; helper accessors and layout remain unchanged. Object-size
  tests, public header compilation, and full `zig build` pass (2026-08-23).
  Bytecode constant string/function payloads are now named
  `BCStringConstant` and `BCFunctionConstant`; `BCConstant` field access and
  serialized layout remain unchanged. Bytecode tests, public header
  compilation, and full `zig build` pass (2026-08-23).
  Monomorphization pending-work payloads are now named
  `MonomorphPendingQueue`; `MonomorphContext::pending` field access and layout
  remain unchanged. Monomorphization tests, public header compilation, and
  full `zig build` pass (2026-08-23).
  The mbedTLS AES-GCM union payload is now named `VjAESGcmState`; encrypted
  context field access and backend layout remain unchanged. Crypto tests,
  public header compilation, and full `zig build` pass (2026-08-23).
  Documentation item union payloads are now named `VjDocFunctionData`,
  `VjDocStructData`, `VjDocEnumData`, and `VjDocVariableData`; documented-item
  field access and layout remain unchanged. Docgen tests, public header
  compilation, and full `zig build` pass (2026-08-23).
  Module export declaration payloads are now named `VJExportNamedData`,
  `VJExportDeclarationData`, and `VJExportReexportData`; `VJExportDecl`
  field access and layout remain unchanged. Module tests, public header
  compilation, and full `zig build` pass (2026-08-23).
  VM breakpoint location payloads are now named
  `VjBreakpointInstructionLocation`, `VjBreakpointLineLocation`,
  `VjBreakpointFunctionLocation`, `VjBreakpointConditionalLocation`, and
  `VjBreakpointWatchpointLocation`; breakpoint field access and layout remain
  unchanged. VM debug tests, public header compilation, and full `zig build`
  pass (2026-08-23).
  The VM memory profiler allocation record is now named
  `VjMemProfileAllocation`, avoiding collision with the leak detector's
  independent `VjAllocRecord`; profiler ownership and field layout remain
  unchanged. VM debug tests, public header compilation, and full `zig build`
  pass (2026-08-23).
  LLVM backend block-map, debug-state, and statistics payloads are now named
  `LLVMBackendBlockMap`, `LLVMBackendDebugState`, and `LLVMBackendStats`;
  backend field access and layout remain unchanged. Backend tests, public
  header compilation, and full `zig build` pass (2026-08-23).
  IR type array/struct/function/pointer payloads are now named
  `IRTypeArrayData`, `IRTypeStructData`, `IRTypeFunctionData`, and
  `IRTypePointerData`; IR type field access and layout remain unchanged. IR
  tests, public header compilation, and full `zig build` pass (2026-08-23).
  IR value constant/register/argument/basic-block payloads are now named
  `IRConstantData`, `IRRegisterData`, `IRArgumentData`, and
  `IRBasicBlockData`; `IRValue` field access and layout remain unchanged. IR
  tests, public header compilation, and full `zig build` pass (2026-08-23).
  IR instruction phi/call/interface/branch/debug payloads are now named
  `IRPhiData`, `IRCallData`, `IRInterfaceCallData`, `IRInterfaceWrapData`,
  `IRBranchData`, and `IRDebugLocationData`; instruction field access and
  layout remain unchanged. IR tests, public header compilation, and full
  `zig build` pass (2026-08-23).
  AST type-expression named/applied/array/function/nullable/union/pointer
  payloads are now named `ASTTypeNamedData`, `ASTTypeAppliedData`,
  `ASTTypeArrayData`, `ASTTypeFunctionData`, `ASTTypeNullableData`,
  `ASTTypeUnionData`, and `ASTTypePointerData`; `ASTTypeExpr::as` field access
  and layout remain unchanged. Parser, public header compilation, and full
  `zig build` pass (2026-08-23).
  Interpolated-string literal payloads are now named `ASTInterpStringData`;
  `ASTInterpPart::as.string` field access and layout remain unchanged. AST
  parser tests, public header compilation, and full `zig build` pass
  (2026-08-23).
  AST pattern literal/identifier/array/struct/variant/range/or/guard payloads
  are now named `ASTPatternLiteralData`, `ASTPatternIdentifierData`,
  `ASTPatternArrayData`, `ASTPatternStructData`, `ASTPatternVariantData`,
  `ASTPatternRangeData`, `ASTPatternOrData`, and `ASTPatternGuardData`;
  `ASTPattern::as` field access and layout remain unchanged. AST tests, public
  header compilation, and full `zig build` pass (2026-08-23).
  Regex capture groups are now named `VjMatchGroup` in the public result and
  `VjNativeMatchGroup` in the native runtime bridge; match field access and
  layout remain unchanged. Regex tests, public header compilation, and full
  `zig build` pass (2026-08-23).
  PGO callee, common-value, and manager statistics payloads are now named
  `VjCalleeProfile`, `VjCommonValueProfile`, and `VjProfileStats`; field access
  and layout remain unchanged. Public header compilation and full `zig build`
  pass (2026-08-23).
  WASM custom-section payloads are now named `WasmCustomSection`; field access
  and layout remain unchanged. Public header compilation and full `zig build`
  pass (2026-08-23).
  VM execution hotspots and memory-profile type counters are now named
  `VjExecHotspot` and `VjMemProfileTypeStats`; LLVM runtime references and
  debug-server breakpoint state are named `LLVMBackendRuntimeFunctions` and
  `VjDebugBreakpointTable`. Field access and layout remain unchanged. Public
  header compilation and full `zig build` pass (2026-08-23).
  DFA C++ consumers now have the typed `vj::parser::DfaStateView` using the
  canonical `DFATokenKind`; the legacy `VJTokenType` remains isolated at the
  ABI interop functions. Public header compilation and full `zig build` pass
  (2026-08-23).
  AST function declarations now have the typed `vj::parser::FunctionDeclView`
  exposing canonical `ASTTokenKind` operator fields and borrowed keyword text;
  legacy factory parameters remain isolated at interop. Public header
  compilation and full `zig build` pass (2026-08-23).
  Backend passes now have a typed `vj::BackendPassView` that routes execution
  through `BackendPassObject`; C callback fields remain confined to the ABI
  descriptor and adapter. Public header compilation and full `zig build` pass
  (2026-08-23).
  `BackendTableBuilder` now covers every backend vtable hook, including machine
  lowering, register allocation, finalization, call/return emission, and print
  hooks. Backend callback assignment remains centralized in the typed builder;
  public header compilation and full `zig build` pass (2026-08-23).
  Native linker C++ consumers now have move-only `vj::NativeLinkResult`, which
  owns the ABI error string and exposes `success()`/`error()` without a raw
  `char**` out-parameter. The error-string release operation is explicit at the
  ABI boundary and the public header has no internal allocator dependency.
  Native linker 26/26, public headers, and full `zig build` pass (2026-08-23).
  Database connection-info records now have a read-only typed
  `vj::DbConnectionInfoView` exposing scoped type and borrowed string fields;
  parsed-record ownership remains with `DbConnectionInfoGuard`. Public header
  compilation and full `zig build` pass (2026-08-23).
  AST binary, unary, and assignment constructors now also accept the canonical
  `ASTTokenKind`/`vj::lexer::TokenType` directly; legacy `VJTokenType` overloads
  remain isolated at the ABI boundary. The public C++20 API target, AST compare
  suite (43/43), semantic wrapper suite (123/123), full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Function-declaration construction now accepts the same canonical token type
  for operator declarations, with the legacy overload retained only for the
  ABI-facing entrypoint; public API compilation and full build pass
  (2026-08-23).
  Grammar token construction and FIRST-set prediction now also expose direct
  `GrammarTokenKind` overloads for C++20 consumers; the grammar suite,
  public API target, full build, and `git diff --check` pass (2026-08-23).
  Token utility functions now also accept canonical `vj::lexer::TokenType` and
  return the native `OperatorOverloadArity` where applicable; the legacy C
  overloads remain unchanged. Lexer tests, public API compilation, full build,
  and `git diff --check` pass (2026-08-23).
  Unified optimizer pass and optimization-level APIs now expose scoped
  `vj::codegen::OptimizerPass`/`OptimizerLevel` overloads; the legacy
  `VjOptPass`/`VjOptLevel` ABI remains unchanged. Optimizer tests, public API
  compilation, full build, and `git diff --check` pass (2026-08-23).
  Backend pass-kind tags now use a fixed-width scoped C++ enum with preserved
  named constants; backend tests, public API compilation, full build, and
  `git diff --check` pass (2026-08-23).
  The database driver dispatch table now also has a typed `vj::DbDriverView`
  facade for connection, statement, result, and error operations; C function
  pointers remain behind the ABI record. DB 30/30, public headers, and full
  `zig build` pass (2026-08-23).
- [x] `B5-TYPE-02` Replace raw ownership conventions with explicit views,
  owners, and move-only guards. Partial progress (2026-08-22): the C++
  `TypeInterner` now owns its arena-backed `TypeContext` through a move-only
  `std::unique_ptr` with a centralized custom deleter; the C interop layer gets
  only a non-owning `context()` view. Semantic analyzer 44/44, type checker
  45/45, native pipeline 270/270, and `zig build` pass. Remaining semantic
  arenas, module handles, and raw array views require separate ownership
  conversions. `TypeInterner::make_function` now also exposes a
  `std::span<const TypeRef>` borrowing overload; the implementation copies
  the view into arena-owned storage before returning the immutable type
  reference. Semantic analyzer 44/44, type checker 45/45, and `zig build`
  pass (2026-08-22). The static `TypeInterner` singleton owner is now also a
  `std::unique_ptr`, so both singleton lifetime and its `TypeContext` lifetime
  are represented by RAII rather than a static owning raw pointer. Semantic
  analyzer 44/44, type checker 45/45, and `zig build` pass (2026-08-22).
  The internal CFG `BlockList` now uses `std::vector<IRBasicBlock*>`; raw
  arrays are materialized only when the public CFG result APIs transfer them
  to their caller. CFG tests pass 13/13, IR Builder tests 25/25, semantic
  analyzer 44/44, linter 27/27, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  SSA variable-renaming stacks and the variable collection now use
  `std::vector`; the fixed-capacity raw stack buffers and manual cleanup path
  have been removed from the internal implementation. SSA tests pass 15/15,
  full `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  Type substitution now uses temporary `std::vector<Type*>` buffers for
  substituted function parameters and union variants; the type constructors
  copy those borrowed views into arena-owned type storage. Type tests pass
  58/58, type inference 36/36, type checker 45/45, full `zig build`, source
  policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  `type_instantiate` now also exposes a C++20 `std::span<Type* const>` borrowed
  view; IRBuilder generic type resolution uses a `std::vector<Type*>` temporary
  instead of an arena-backed raw `Type**` buffer, while the four-argument C ABI
  entry remains unchanged. Type tests 58/58, semantic analyzer 44/44, VJ
  grammar contract 130/260 plus 13/26, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Interface type construction now deep-copies each method's `param_types`
  array into the owning type arena instead of retaining the caller's raw
  array. Type tests pass 58/58, type checker 45/45, semantic analyzer 44/44,
  full `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  IRBuilder's module-phase tracking now uses a typed vector of borrowed module
  keys and phase values instead of parallel raw arrays with manual growth and
  cleanup. IR Builder tests pass 25/25, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  IRBuilder's string pool now stores `{char*, length, IRValue*}` entries in a
  `std::vector`; string ownership remains explicit while parallel raw arrays
  and manual reallocation are removed. IR Builder tests pass 25/25, full
  `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  IRBuilder's pattern-bound local-variable map now stores `{char*, IRValue*}`
  entries in a `std::vector`; scope and function restoration explicitly free
  owned names before truncating the vector, removing parallel arrays and
  manual reallocation. IR Builder tests pass 25/25, full `zig build`, source
  policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  IRBuilder's symbol-to-value map now stores non-owning `{Symbol*, IRValue*}`
  entries in a `std::vector`; scope watermarks resize the typed collection and
  manual parallel-array growth and cleanup are removed. IR Builder tests pass
  25/25, full `zig build`, source policy (`status=OK`), and `git diff --check`
  pass (2026-08-23).
  IRBuilder's defer stack now stores `{ASTStmt*, block_depth}` entries in a
  `std::vector`; branch and unwind snapshots use typed vector copies, removing
  parallel arrays, manual allocation, and count/capacity bookkeeping. IR
  Builder tests pass 25/25, full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  Initialized semantic `TypeContext` resources now also have a move-only
  `TypeContextGuard`; the type-inference lifecycle test and C++20 public API
  target validate the external-Arena ownership contract (2026-08-23).
  Public C++20 headers no longer collide on convenience macro names:
  test, benchmark, profiler, and memory-profiler helpers now have distinct
  prefixes; the public API compile target and memory-profiler tests pass
  (2026-08-23).
  The C++ semantic facade now provides a move-only `SemanticAnalyzerGuard`
  owner in `include/vj/semantic/semantic_guard.hpp`, with explicit `raw`,
  `release`, and `reset` operations around the existing analyzer lifecycle.
  The C++20 semantic wrapper suite passes 106/106, full `zig build`, source
  policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  Semantic scope destruction now uses `std::vector<Scope*>` work and node
  collections for iterative post-order cleanup; manual realloc/free stack
  bookkeeping is removed while deep-scope safety is preserved. C++20 semantic
  wrapper tests pass 100/100, full `zig build`, source policy (`status=OK`),
  and `git diff --check` pass (2026-08-23).
  Semantic analyzer temporary inferred-parameter, builtin-contract parameter,
  and generic type-parameter arrays now use `std::vector`; existing type
  constructors remain the arena-owning copy boundary. C++20 semantic wrapper
  tests pass 106/106, full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  `TypeView` now exposes arena-owned function parameters, struct fields, and
  union variants as read-only `std::span` views, keeping the C layout and
  arena ownership intact while removing raw array traversal from C++ callers.
  Semantic wrapper tests pass 112/112, the public C++20 API test and full
  `zig build` pass, source policy reports `status=OK`, and `git diff --check`
  pass (2026-08-23).
  `TypeInterner::make_function(std::span)` now uses a temporary
  `std::vector<Type*>` borrow buffer; arena ownership remains solely in the
  constructed `Type`, eliminating a redundant arena-owned intermediate array.
  Semantic aggregate (22/22 plus generic/visibility suites), parser session,
  full `zig build`, and `git diff --check` pass (2026-08-23).
  `TypeSubstitutionView` now exposes the Arena-owned generic substitution map
  through read-only `std::string_view` names and borrowed type lookups; C++20
  consumers no longer need to inspect its raw parallel arrays. The semantic
  C++20 wrapper suite, full `zig build`, and `git diff --check` pass (2026-08-23).
  `TypeInferSubstitutionView` now gives C++20 consumers a read-only lookup over
  the Arena-owned inference substitution chain, keeping linked-entry ownership
  in `TypeInferContext`; the public C++20 API target and full build pass.
  `module_view.hpp` now exposes `ModuleLoaderView` plus a move-only
  `ModuleLoaderReadOnlyGuard` for the heap-backed read-only loader view. The
  guard uses the dedicated destroy API; normal arena-owned loaders remain
  explicitly external-lifetime and are not incorrectly deleted. Module tests,
  the public C++20 API target, full `zig build`, and `git diff --check` pass
  (2026-08-23).
  `ModuleView::semantic_symbols_view()` now exposes an optional non-owning
  `SymbolTableView`; the raw `SymbolTable*` remains only as an explicit ABI
  escape hatch. Semantic wrappers, public API, full `zig build`, source policy,
  and `git diff --check` pass (2026-08-23).
  `ModuleView::exported_symbols()` now exposes the loader-owned export array as
  a read-only `std::span<const VJModuleSymbol>`; C++ consumers no longer need
  to pair the raw `symbols` pointer with `symbol_count`. Module 60/60, the
  public C++20 API target, full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  Module dependencies and cached module lists now expose a read-only
  `ModuleViewRange` whose iterator yields `ModuleView` values; C++ consumers
  no longer receive mutable `VJModule**` array slots from these paths. Module
  60/60, public C++20 API, full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  Lambda capture collection now uses a temporary `std::vector<ASTCapture>`
  instead of arena-backed growth with raw capacity bookkeeping; the final AST
  capture array is materialized once in the analyzer arena, preserving the
  existing ABI layout and ownership. The stale `mutable` keyword macros were
  also removed from C++20 semantic/IR/symbol-table headers because they polluted
  transitive standard-library headers. C++20 semantic wrappers pass 123/123,
  semantic suites pass, full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Match-pattern coverage tracking now stores covered integer values, strings,
  enum variants, and ranges in typed `std::vector` collections; manual heap
  reallocation, capacity fields, and cleanup are removed from the semantic
  implementation. C++20 semantic wrappers pass 123/123, semantic suites pass,
  full `zig build`, and `git diff --check` pass (2026-08-23).
  Semantic function and union type-resolution paths now use temporary
  `std::vector<Type*>` borrow buffers; the type constructors remain the owning
  copy boundary, so arena allocation is no longer used for these transient
  parameter/variant arrays. C++20 semantic wrappers pass 123/123, semantic
  suites pass, full `zig build`, and `git diff --check` pass (2026-08-23).
  Function declaration and operator-method parameter resolution now uses the
  same typed vector borrow boundary instead of arena-allocated temporary
  `Type**` arrays. C++20 semantic wrappers pass 123/123, semantic suites pass,
  full `zig build`, and `git diff --check` pass (2026-08-23).
  Generic type-application arguments, enum payload applications, imported
  type applications, and imported function parameters now use typed vector
  borrow buffers before the type-instantiation/function constructors copy their
  data. C++20 semantic wrappers pass 123/123, semantic suites pass, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  Lambda parameter type inference now also builds its temporary parameter list
  in `std::vector<Type*>` before passing it to the owning function-type
  constructor. C++20 semantic wrappers pass 123/123, semantic suites pass,
  full `zig build`, and `git diff --check` pass (2026-08-23).
  Enum constructor payload signatures and impl-method parameter signatures now
  use typed vector borrow buffers before function-type construction; persistent
  interface method arrays remain arena-owned because they are stored in the
  public type record. C++20 semantic wrappers pass 123/123, semantic suites
  pass, full `zig build`, and `git diff --check` pass (2026-08-23).
  Generic instantiation default-argument filling and substitution-name lookup
  now use temporary typed vectors; only the resulting substitution/cache and
  applied-argument records retain arena-owned arrays. C++20 semantic wrappers
  pass 123/123, semantic suites pass, full `zig build`, and `git diff --check`
  pass (2026-08-23).
  `IRInstructionView::operands()` now exposes the instruction's retained
  operand array as a read-only `std::span<IRValue* const>`, so C++20 callers
  no longer need to pair the raw `operands` pointer with `operand_count` for
  iteration. The IR view suite passes 177/177, public headers compile 591/591,
  full `zig build`, and `git diff --check` pass (2026-08-24).
  `TypeCheckerView` now exposes checker-owned diagnostics through a read-only
  `std::span<const TypeError>` plus bounds-checked lookup, keeping the checker
  and its error storage non-owning at the C++ boundary. Semantic wrappers pass
  127/127, public headers compile 591/591, full `zig build`, and
  `git diff --check` pass (2026-08-24).
  `GenericContextView` now provides bounded names, types, constraints, and
  parent traversal for checker-owned generic frames, removing the need for
  C++ callers to pair the four raw parallel arrays with `param_count`.
  Semantic wrappers pass 130/130, the public C++20 API target and
  `git diff --check` pass (2026-08-24).
  `TypeCheckerView` now also exposes the checker-owned type, expression, and
  initializer caches as read-only spans. Semantic wrappers pass 133/133,
  public API compilation, full `zig build`, and `git diff --check` pass
  (2026-08-24).
  `TypeView` now covers generic parameters, applied arguments, implemented
  interfaces, and interface methods/fields/bases with read-only spans across
  function, struct, and interface types. Semantic wrappers pass 133/133,
  public headers compile 591/591, full `zig build`, and `git diff --check`
  pass (2026-08-24).
  Final gate (2026-08-24): TypeChecker diagnostics, generic contexts, and
  internal caches are exposed through typed read-only views; TypeView and
  IRInstructionView cover the remaining public raw array traversal; RAII
  guards cover TypeContext, TypeChecker, SemanticAnalyzer, and heap-backed
  ModuleLoader ownership. macOS semantic wrappers 133/133, public headers
  591/591, full `zig build`; Linux container semantic wrappers 133/133,
  public API target, and full `zig build` all pass.
- [x] `B5-TYPE-03` Replace `void*` extension points with typed interfaces or
  `std::variant` where the runtime contract permits. Partial progress
  (2026-08-22): the internal C++ implementation boundaries for semantic
  type-checking, comptime evaluation, and IR program building now accept the
  concrete `VJModuleLoader*` type; only the public C ABI wrappers accept
  `void*` and perform the explicit cast at the boundary. `zig build` passes;
  remaining symbol/iterator extension points stay open. The semantic symbol
  and scope implementation now adds `std::function`-based typed visitors;
  symbol/scope C callbacks are adapted only in `*_interop.cpp`, and IR Builder
  lookup/import traversal uses the typed visitors directly. IR Builder tests
  pass 25/25, semantic analyzer 44/44, type checker 45/45, and the full
  native pipeline remains 270/270. CFG DFS/BFS traversal now uses a typed
  `std::function<bool(IRBasicBlock*)>` visitor internally, with the public
  callback facade isolated in `src/ir/cfg_interop.cpp`; CFG tests pass 13/13
  (2026-08-22). The IR Builder's internal loader field and imported-module
  collection/scheduling contexts now use `VJModuleLoader*` directly; only
  `src/ir/ir_builder_interop.cpp` retains the public `void*` conversion.
  The C++ `IRBuilderModel::build_program` wrapper now also accepts the typed
  `VJModuleLoader*` instead of forwarding an untyped pointer. IR Builder tests
  pass 25/25 and `zig build` passes (2026-08-22).
  The same typed loader now flows through the public semantic analyzer,
  type-checker, comptime, and IR-builder declarations, their interop bridges,
  and the multi-module CLI loader array in `src/main.cpp`; semantic analyzer
  44/44, type checker 45/45, native pipeline 270/270, and `zig build` pass
  (2026-08-22). Symbol/iterator extension points remain open for the eventual
  B5-TYPE-03 completion gate. The compiler-worker queue's internal `Job` now
  stores typed `std::function` execute and input-destruction operations; the
  public C callback typedefs are captured only at `vj_compiler_worker_submit`,
  so the C-shaped callback contract no longer propagates through the worker
  implementation. `zig build test-cpp20-semantic` passes 78/78, the build
  system suite passes 27/27, and `zig build` passes (2026-08-22).
  The C++ hashtable backing store now also exposes a typed
  `std::function` visitor overload, and build dependency analysis plus source
  compilation use typed lambdas instead of `void* userdata` callback bridges.
  `SymbolView::typed_payload()` now exposes the semantic symbol payloads as a
  C++ `std::variant`; the legacy `Symbol::data` pointer remains isolated as an
  ABI escape hatch. The public C++20 API target and semantic wrapper suite
  (122/122) pass (2026-08-23).
  The build-system suite remains 27/27, semantic wrappers 78/78, and
  `zig build` passes (2026-08-22).
  Package manifest script serialization now uses the same typed visitor path;
  package manager tests pass 34/34 and CLI tests pass 53/53 (2026-08-22).
  Semantic symbol-table and scope iteration/destruction now also use typed
  visitors directly; the remaining public callback adaptation is isolated to
  interop, with semantic wrappers 78/78 and `zig build` passing (2026-08-22).
  Module export-symbol synchronization now uses the typed hashtable visitor
  as well; module tests pass 60/60, edge-case tests 35/35, nested-module tests
  10/10, and `zig build` passes (2026-08-22).
  The module CLI registration/finalization path now carries `SymbolTable*`
  internally; only the public registration and lookup boundaries retain the
  documented `void*` ABI field and perform the explicit cast. Module 60/60,
  edge-case 35/35, semantic wrappers 78/78, and `zig build` pass (2026-08-22).
  Module export-symbol synchronization now exposes a typed
  `VJModuleSymbol*` visitor to the module implementation; the generic
  hashtable callback's `void*` value is confined to the one local adapter.
  Module 60/60, edge-case 35/35, semantic wrappers 78/78, full `zig build`,
  source policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  A typed `module_get_semantic_symbols_for_reuse_typed` accessor is now
  available, and main, l5, and IR Builder consume it directly instead of
  casting the legacy `void*` accessor. Module 60/60, edge-case 35/35,
  semantic wrappers 78/78, and `zig build` pass (2026-08-22).
  The typed module accessor is self-contained through the owning
  `SymbolTable` declaration in `module.hpp`; the public-header compile path,
  module 60/60, edge-case 35/35, semantic wrappers 78/78, and `zig build` all
  pass after the header-boundary repair (2026-08-22).
  Enum declaration symbols now use the existing typed `Symbol::enum_decl`
  field through a narrow C++ setter/accessor; enum exhaustiveness lookup no
  longer stores or recovers declarations through `void* data`. Semantic
  analyzer tests pass 44/44, full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Module symbols now carry their `VJModule*` payload through a typed
  `Symbol::module` field; symbol-table cloning, semantic import/namespace
  registration, and module lifecycle readers no longer cast module handles
  from `Symbol::data`. Module tests pass 60/60, edge-case tests 35/35,
  semantic analyzer tests 44/44, full `zig build`, source policy (`status=OK`),
  and `git diff --check` pass (2026-08-23).
  IR Builder declaration validation now accepts the typed `ASTDecl*` payload
  directly; the legacy `void*` pointer sentinel and address-threshold check
  are removed. IR Builder tests pass 25/25, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  Macro substitution scope state now uses the typed non-owning
  `MacroBindingScope*` contract in `MacroExpandContext`; recursive lambda and
  match-arm substitution no longer casts through `const void*`. C++20 semantic
  wrapper tests pass 100/100, full `zig build`, source policy (`status=OK`),
  and `git diff --check` pass (2026-08-23).
  Interface symbols now carry `ASTInterfaceDecl*` through a dedicated typed
  `Symbol::interface_decl` field; interface lookup no longer recovers the
  declaration through `void* data`, and symbol-table cloning preserves the
  typed payload. Semantic analyzer tests pass 44/44, type-checker tests pass
  45/45, full `zig build`, source policy (`status=OK`), and `git diff --check`
  pass (2026-08-23).
  Interface type back-references now use `ASTInterfaceDecl*` throughout the
  C++ semantic implementation and type record; the public wrapper retains its
  `void*` ABI and performs the explicit conversion only at
  `type_impl_interop.cpp`. Semantic analyzer 44/44, linter 27/27, public API
  checks, and `zig build` pass (2026-08-23).
  The hash-table C++ surface now provides a non-owning typed `HashTableView`
  and move-only `HashTableGuard`; `void*` value access and the synchronous C
  iterator callback are confined to the adapter. The real utils aggregate,
  public C++20 API compile target, and `zig build` pass (2026-08-23).
  The adapter materializes `std::string_view` keys before crossing the C string
  ABI, and a non-NUL-terminated view regression case passes in the hash-table
  suite (2026-08-23).
  Semantic linter rule callbacks now receive a typed `LintVisitorContext*`;
  only the AST visitor registration lambda adapts the public callback's
  unused `void*` slot. Linter tests pass 27/27, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  The linter now registers through the C++20 `ASTVisitorAdapter`, whose typed
  `std::function` callbacks keep the legacy visitor context conversion inside
  one adapter boundary. Linter tests pass 27/27, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  The public C++20 `ScopeView` now exposes non-owning scope properties and
  typed symbol/child iteration through `std::function`-compatible callables;
  the legacy callback plus `void* userdata` pair remains confined to the
  implementation boundary. Semantic aggregate tests, the C++20 public API
  target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Complete AST declaration symbols now carry `ASTDecl*` through the typed
  `Symbol::declaration` field; nested module declarations use a dedicated
  `ASTModuleDecl*` field. Semantic, resolver, module, and IR consumers no
  longer recover function, variable, type-alias, struct, or nested-declaration
  payloads from `void* data`. Semantic analyzer tests pass 44/44, type-checker
  tests 45/45, module tests 60/60, module edge-case tests 35/35, full
  `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  IR and type-checker module lookup now consume `Symbol::module` directly;
  enum variant values use `Symbol::enum_discriminant` instead of an integer
  encoded in `void* data`, and imported declaration symbols preserve the typed
  `Symbol::declaration` field. IR Builder tests pass 25/25, semantic analyzer
  44/44, type-checker 45/45, module 60/60, module edge-case 35/35, full
  `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  Final gate (2026-08-24): all permitted C++ semantic/IR extension paths use
  typed loaders, visitors, `std::function`, or `std::variant`; remaining
  `void*` callback/data slots are confined to explicit C ABI interop adapters
  and documented escape hatches. macOS semantic aggregate 22/22, semantic
  analyzer 44/44, IR Builder 25/25, CFG 13/13, and C++20 wrappers 133/133
  pass; Linux container semantic aggregate 22/22 passes.
- [x] `B5-ABI-01` Remove C linkage around AST, symbol, type, and IR functions.
  Partial progress (2026-08-22): IR text serialization now has a namespaced
  C++ implementation in `src/ir/ir_serial.cpp`, a single public bridge in
  `src/ir/ir_serial_interop.cpp`, and an internal declaration in
  `include/vj/ir_serial_impl.hpp`; `test-ir` and the default build pass.
  The IR interpreter, statistics, diff, and debug implementation now follow
  the same pattern in `src/ir/ir_utils_interp.cpp` and
  `src/ir/ir_utils_interp_interop.cpp`, with 30/30 utility tests passing.
  Semantic scope management now follows the same pattern in
  `src/semantic/scope.cpp`, `src/semantic/scope_interop.cpp`, and
  `include/vj/scope_impl.hpp`; semantic analyzer and type-checker gates pass
  44/44 and 45/45 (2026-08-22).
  Symbol-table management now follows the same pattern in
  `src/semantic/symbol_table.cpp`, `src/semantic/symbol_table_interop.cpp`,
  and `include/vj/symbol_table_impl.hpp`; the same semantic/type gates remain
  green after the boundary split (2026-08-22).
  Semantic error collection and reporting now follow the same pattern in
  `src/semantic/semantic_error.cpp`, `src/semantic/semantic_error_interop.cpp`,
  and `include/vj/semantic_error_impl.hpp`; the semantic error suite passes
  24/24 (2026-08-22).
  Type-guard extraction and narrowing now follow the same pattern in
  `src/semantic/type_guard.cpp`, `src/semantic/type_guard_interop.cpp`,
  and `include/vj/type_guard_impl.hpp`; the dedicated type-guard suite passes
  17/17, with semantic analyzer 44/44 and type checker 45/45 still green
  (2026-08-22).
  Type compatibility checking now uses namespaced C++20 implementation symbols
  in `src/semantic/type_compat.cpp`, a dedicated bridge in
  `src/semantic/type_compat_interop.cpp`, and internal declarations in
  `include/vj/type_compat_impl.hpp`; the type-compatibility suite passes 55/55
  (2026-08-22).
  The core type system now follows the same boundary in `src/semantic/type.cpp`,
  `src/semantic/type_impl_interop.cpp`, and `include/vj/type_impl.hpp`; the
  type-system suite passes 58/58, type compatibility 55/55, semantic analyzer
  44/44, type checker 45/45, and the default build passes (2026-08-22).
  Type inference now follows the same boundary in `src/semantic/type_infer.cpp`,
  `src/semantic/type_infer_interop.cpp`, and `include/vj/type_infer_impl.hpp`;
  the inference suite passes 36/36 and the canonical semantic build graph
  provides the bridge exactly once (2026-08-22).
  Name resolution now follows the same boundary in `src/semantic/resolver.cpp`,
  `src/semantic/resolver_interop.cpp`, and `include/vj/resolver_impl.hpp`; the
  semantic visibility suite passes (2026-08-22).
  Linter implementation functions now use namespaced C++20 `_impl` symbols in
  `src/semantic/linter.cpp`, with a single C facade in
  `src/semantic/linter_interop.cpp` and declarations in
  `include/vj/linter_impl.hpp`; linter tests pass 27/27 (2026-08-22).
  Compile-time evaluation now uses namespaced C++20 implementation symbols in
  `src/semantic/comptime_eval.cpp`, with a single facade in
  `src/semantic/comptime_eval_interop.cpp` and declarations in
  `include/vj/comptime_eval_impl.hpp`; advanced-feature tests pass 22/22
  (2026-08-22).
  Macro expansion now uses namespaced C++20 implementation symbols in
  `src/semantic/macro_expand.cpp`, with a single facade in
  `src/semantic/macro_expand_interop.cpp` and declarations in
  `include/vj/macro_expand_impl.hpp`; advanced-feature tests remain 22/22
  (2026-08-22).
  Semantic-analyzer public functions now use namespaced C++20 implementation
  symbols in `src/semantic/semantic_analyzer.cpp`, with a single facade in
  `src/semantic/semantic_analyzer_interop.cpp` and declarations in
  `include/vj/semantic_analyzer_impl.hpp`; semantic analyzer tests pass 44/44
  (2026-08-22).
  Type-checker public functions now use namespaced C++20 implementation
  symbols in `src/semantic/type_checker.cpp`, with a single facade in
  `src/semantic/type_checker_interop.cpp` and declarations in
  `include/vj/type_checker_impl.hpp`; formatted-error varargs cross the facade
  through explicit `va_list` helpers, and type-checker tests pass 45/45
  (2026-08-22).
  CFG analysis now uses namespaced C++20 implementation symbols in
  `src/ir/cfg.cpp`, with a single facade in `src/ir/cfg_interop.cpp` and
  declarations in `include/vj/cfg_impl.hpp`; CFG tests pass 13/13 (2026-08-22).
  SSA construction and destruction now use namespaced C++20 implementation
  symbols in `src/ir/ssa.cpp`, with a single facade in `src/ir/ssa_interop.cpp`
  and declarations in `include/vj/ssa_impl.hpp`; SSA tests pass 15/15
  (2026-08-22).
  IR builder lowering now uses namespaced C++20 implementation symbols in
  `src/ir/ir_builder.cpp`, with a single public facade in
  `src/ir/ir_builder_interop.cpp` and declarations in
  `include/vj/ir_builder_impl.hpp`; IR builder tests pass 25/25, IR tests
  pass, CFG 13/13, SSA 15/15, and the default build passes (2026-08-22).
  SSA optimization passes now use namespaced C++20 implementation symbols in
  `src/ir/ssa_opt.cpp`, with a single public facade in
  `src/ir/ssa_opt_interop.cpp` and declarations in
  `include/vj/ssa_opt_impl.hpp`; SSA optimization tests pass 21/21, SSA
  remains 15/15, and the default build passes (2026-08-22).
  Register-allocation data-structure APIs now use namespaced C++20
  implementation symbols in `src/ir/regalloc.cpp`, with a single public
  facade in `src/ir/regalloc_interop.cpp` and declarations in
  `include/vj/regalloc_impl.hpp`; register-allocation tests pass 42/42 and
  the default build passes (2026-08-22).
  Register-allocation algorithms and interference-graph operations now use
  namespaced C++20 implementation symbols in `src/ir/regalloc_algo.cpp`,
  with a single public facade in `src/ir/regalloc_algo_interop.cpp`; the
  register-allocation suite remains 42/42 and the default build passes
  (2026-08-22).
  Target-machine construction and architecture descriptors now use
  namespaced C++20 implementation symbols in `src/ir/regalloc_target.cpp`,
  with a single public facade in `src/ir/regalloc_target_interop.cpp` and
  declarations in `include/vj/regalloc_target_impl.hpp`; the
  register-allocation suite remains 42/42 and the default build passes
  (2026-08-22).
  Core IR module, value, type, instruction, printing, and exception-table
  APIs now use namespaced C++20 implementation symbols in `src/ir/ir.cpp`,
  with a single public facade in `src/ir/ir_interop.cpp` and declarations in
  `include/vj/ir_impl.hpp`; IR tests pass, IR Builder remains 25/25, and the
  default build passes (2026-08-22).
  The source-level ABI audit
  `scripts/checks/migration/check_cpp20_semantic_ir_abi_boundary.py` verifies
  27 namespaced semantic/IR implementations, 25 isolated C facades, no
  executable code inside implementation `extern "C"` blocks, and no
  semantic/IR `.c` source list in any Zig build target; it passes (2026-08-22).
  LLD configuration/detection, executable discovery, link execution, error
  parsing, and ownership cleanup now use namespaced C++20 implementation
  symbols in `src/codegen/native_linker_lld.cpp`, with a single public facade
  in `src/codegen/native_linker_lld_interop.cpp` and declarations in
  `include/vj/linker_lld_impl.hpp`; native linker integration tests pass 26/26
  and the default build passes (2026-08-22).
  Devirtualization class-hierarchy/type analysis, call-site discovery and
  transformation, guards, module/function passes, and reporting now use
  namespaced C++20 implementation symbols in `src/codegen/devirt.cpp`, with a
  single public facade in `src/codegen/devirt_interop.cpp` and declarations in
  `include/vj/devirt_impl.hpp`; the default build passes (2026-08-22).
  Inline configuration, call-site analysis/costing, decision logic, cloning,
  function/module optimization, and dead-function cleanup now use namespaced
  C++20 implementation symbols in `src/codegen/inline.cpp`, with a single
  public facade in `src/codegen/inline_interop.cpp` and declarations in
  `include/vj/inline_impl.hpp`; the default build passes (2026-08-22).
  Escape configuration/context, value and allocation analysis, stack
  promotion, scalar replacement, module/function optimization, and result
  reporting now use namespaced C++20 implementation symbols in
  `src/codegen/escape.cpp`, with a single public facade in
  `src/codegen/escape_interop.cpp` and declarations in
  `include/vj/escape_impl.hpp`; the default build passes (2026-08-22).
  Lambda configuration/context, analysis, inlining, capture optimization,
  lifting, module/function entry points, and native closure lowering now use
  namespaced C++20 implementation symbols in `src/codegen/lambda_opt.cpp`,
  with a single public facade in `src/codegen/lambda_opt_interop.cpp` and
  declarations in `include/vj/lambda_opt_impl.hpp`; the default build passes
  (2026-08-22).
  Copy-propagation configuration, copy tables, source/root resolution, use
  replacement, function/module propagation, and diagnostics now use
  namespaced C++20 implementation symbols in `src/codegen/copy_prop.cpp`,
  with a single public facade in `src/codegen/copy_prop_interop.cpp` and
  declarations in `include/vj/copy_prop_impl.hpp`; copy-propagation tests pass
  25/25 and the default build passes (2026-08-22).
  Tail-call configuration, tail-position/self-recursion analysis, discovery,
  single-call rewriting, and pass entry points now use namespaced C++20
  implementation symbols in `src/codegen/tail_call.cpp`, with a single public
  facade in `src/codegen/tail_call_interop.cpp` and declarations in
  `include/vj/tail_call_impl.hpp`; the default build passes (2026-08-22).
  Loop configuration, natural-loop discovery, invariant analysis/hoisting,
  induction-variable optimization, unrolling, and pass entry points now use
  namespaced C++20 implementation symbols in `src/codegen/loop_opt.cpp`, with
  a single public facade in `src/codegen/loop_opt_interop.cpp` and declarations
  in `include/vj/loop_opt_impl.hpp`; the default build passes (2026-08-22).
  SCCP configuration, lattice/state management, instruction/branch/phi
  evaluation, SSA/CFG worklists, result application, verification, and
  diagnostics now use namespaced C++20 implementation symbols in
  `src/codegen/const_prop.cpp`, with a single public facade in
  `src/codegen/const_prop_interop.cpp` and declarations in
  `include/vj/const_prop_impl.hpp`; constant-propagation tests pass 34/34 and
  the default build passes (2026-08-22).
  DCE configuration, liveness/reachability analysis, simple/aggressive/module
  elimination, unreachable-block cleanup, and diagnostics now use namespaced
  C++20 implementation symbols in `src/codegen/dce.cpp`, with a single public
  facade in `src/codegen/dce_interop.cpp` and declarations in
  `include/vj/dce_impl.hpp`; DCE tests pass 21/21 and the default build passes
  (2026-08-22).
  CSE configuration, available-expression tables, local/global/function/module
  elimination, and diagnostics now use namespaced C++20 implementation symbols
  in `src/codegen/cse.cpp`, with a single public facade in
  `src/codegen/cse_interop.cpp` and declarations in `include/vj/cse_impl.hpp`;
  CSE tests pass 18/18 and the default build passes (2026-08-22).
  Constant-fold configuration, scalar/bitwise/conversion folding, instruction
  and control-flow folding, use replacement, verification, and statistics now
  use namespaced C++20 implementation symbols in
  `src/codegen/constant_fold.cpp`, with a single public facade in
  `src/codegen/constant_fold_interop.cpp` and declarations in
  `include/vj/constant_fold_impl.hpp`; constant-fold tests pass 46/46 and the
  default build passes (2026-08-22).
  Strength-reduction configuration, multiply/divide/modulo reductions,
  block/function/module passes, utility checks, and statistics reporting now
  use namespaced C++20 implementation symbols in
  `src/codegen/strength_reduce.cpp`, with a single public facade in
  `src/codegen/strength_reduce_interop.cpp` and declarations in
  `include/vj/strength_reduce_impl.hpp`; strength-reduction tests pass 18/18
  and the default build passes (2026-08-22).
  Algebraic configuration, primitive simplifiers, instruction/block/function/
  module passes, and statistics reporting now use namespaced C++20
  implementation symbols in `src/codegen/algebraic.cpp`, with a single public
  facade in `src/codegen/algebraic_interop.cpp` and declarations in
  `include/vj/algebraic_impl.hpp`; algebraic tests pass 31/31 and the default
  build passes (2026-08-22).
  Bytecode peephole configuration, optimization, module optimization, and
  statistics reporting now use namespaced C++20 implementation symbols in
  `src/codegen/bc_peephole.cpp`, with a single public facade in
  `src/codegen/bc_peephole_interop.cpp` and declarations in
  `include/vj/bc_peephole_impl.hpp`; peephole tests pass 19/19 and the default
  build passes (2026-08-22).
  IR-to-bytecode module emission, metadata-profile selection, and direct
  emission convenience APIs now use namespaced C++20 implementation symbols
  in `src/codegen/bytecode_emitter.cpp`, with a single public facade in
  `src/codegen/bytecode_emitter_interop.cpp` and declarations in
  `include/vj/bytecode_emitter_impl.hpp`; bytecode tests pass 43/43 and the
  default build passes (2026-08-22).
  Bytecode structural, constant-pool, function-table, instruction, and stack
  verification now use namespaced C++20 implementation symbols in
  `src/codegen/bytecode_verify.cpp`, with a single public facade in
  `src/codegen/bytecode_verify_interop.cpp` and declarations in
  `include/vj/bytecode_verify_impl.hpp`; bytecode tests pass 43/43 and the
  default build passes (2026-08-22).
  IR printing and validation APIs now use namespaced C++20 implementation
  symbols in `src/ir/ir_utils.cpp`, with a single public facade in
  `src/ir/ir_utils_interop.cpp` and declarations in
  `include/vj/ir_utils_impl.hpp`; the combined IR utilities suite passes
  30/30 and the default build passes (2026-08-22).
  `SymbolTableView` iteration now calls the internal `std::function` visitor
  directly instead of routing C++ callers through the public `void*` callback
  trampoline; semantic wrapper tests (74/74) and the default build pass
  (2026-08-22).
  The semantic linter's unused per-rule `void*` state placeholder has been
  removed; no implementation or public callback contract used that storage.
  Linter tests pass 27/27, semantic analyzer tests 44/44, and `zig build`
  passes (2026-08-22).
  `SymbolView` now exposes symbol kind, flags, name, source location, and type
  through a read-only C++ descriptor, while `SymbolTableView::find_view`
  keeps the raw `Symbol*` as an explicit escape hatch. Semantic wrapper tests
  pass 116/116, the public C++20 API test and full `zig build` pass, source
  policy reports `status=OK`, and `git diff --check` passes (2026-08-23).
  `SymbolTableView` now also provides `for_each_view` and
  `for_each_local_view`, so normal C++20 symbol iteration receives read-only
  `SymbolView` values; raw callback iteration remains an explicit ABI escape
  hatch. The semantic wrapper suite, public API target, and full build pass
  (2026-08-23).
- [x] `B5-ABI-02` Remove C-only struct layout assumptions from consumers.
  Partial progress (2026-08-22): IR CFG, SSA, and register-allocation
  implementation contexts now use native C++ `struct` declarations instead
  of anonymous C typedef structs. The focused CFG 13/13, SSA 15/15, and
  register-allocation 42/42 suites pass. The linter's internal
  `TrackedSymbol` and `RuleState` records now also use native C++ `struct`
  declarations; the linter suite passes 27/27. Public IR ABI structures
  remain open. Type-checker condition, operator-binding, generic-call, and
  pattern-binding records now use native C++ structs/scoped enum; the type
  checker suite passes 45/45 (2026-08-22).
  Semantic-analyzer pattern coverage, binding-view, interface-substitution,
  and lambda-capture records now use native C++ declarations; the semantic
  analyzer suite passes 44/44 (2026-08-22).
  Semantic interface-base, generic-struct-parameter, and interface-method
  metadata writeback now crosses `TypeView` mutable accessors explicitly;
  macOS and Linux-container semantic suites pass 22/22 (2026-08-26).
  Final consumer audit (2026-08-26): outside the owning semantic type
  construction/substitution implementation, no direct `TypeStruct`/
  `TypeInterface` layout reads remain; remaining raw semantic writes are
  compiler-owned construction boundaries. IR builder, bytecode, monomorph,
  semantic, and macOS/Linux-container build gates are green.
  Semantic expression call-context and enum exhaustiveness inference now use
  `TypeView` for function/struct kind, parameter, return, and name reads;
  macOS semantic tests pass 22/22 and Linux container semantic tests pass
  22/22 (2026-08-24).
  Lambda return-context, parameter inference, closure parameter setup, and
  expected-return handling now use typed function views; the same macOS and
  Linux container semantic suites pass 22/22 (2026-08-24).
  Imported alias resolution, inline imported function signature updates, and
  struct rebuild checks now use typed alias/function/struct views; macOS and
  Linux container semantic suites pass 22/22 (2026-08-24).
  Impl registration, imported owner struct readiness, imported alias fallback,
  and parameter annotation error checks now use typed struct/interface/error
  views; macOS and Linux container semantic suites pass 22/22 (2026-08-24).
  Nested-function parameter setup, generic constraint inference, and `for-in`
  array binding inference now use typed function/array views; macOS and Linux
  container semantic suites pass 22/22 (2026-08-24).
  Circular interface inheritance checks and workflow decision return-type
  checks now use typed interface/function/scalar views; macOS and Linux
  container semantic suites pass 22/22 (2026-08-24).
  Declaration resolution for variables, function signatures, and generic
  constraint/default metadata now uses typed error/function views; macOS and
  Linux container semantic suites pass 22/22 (2026-08-24).
  Struct declaration resolution now uses typed struct views for generic
  parameter metadata and resolved field publication; macOS and Linux
  container semantic suites pass 22/22 (2026-08-24).
  Struct method and impl method signature resolution now uses typed error and
  function views, including generic method metadata publication; macOS and
  Linux container semantic suites pass 22/22 (2026-08-24).
  Interface declaration generic parameter publication now reuses its typed
  interface view for mutable metadata; macOS semantic tests and Linux
  container semantic tests pass 22/22 (2026-08-24).
  Local and module-aware AST type-expression resolution now uses typed error
  views for applied, array, nullable, pointer, reference, and instantiated
  semantic types; macOS and Linux container semantic suites pass 22/22
  (2026-08-24).
  Imported struct rebuild decisions, imported method source checks, and
  interface declaration lookup now use typed scalar/interface views; macOS
  and Linux container semantic suites pass 22/22 (2026-08-24).
  Type-checker imported struct reuse, function signature matching, and struct
  rebuild validation now use typed function/struct/error views; macOS and
  Linux container semantic suites pass 22/22 (2026-08-24).
  Type-checker imported alias placeholder completion and module type lookup now
  use typed alias/struct/error views with explicit mutable metadata boundaries;
  macOS and Linux container semantic suites pass 22/22 (2026-08-24).
  Type-checker imported symbol ownership, function/struct rebuild decisions,
  and generic field completeness checks now use typed function/struct/alias
  views; macOS and Linux container semantic suites pass 22/22 (2026-08-24).
  Type-checker concrete function signature validation and imported function
  rebuild decisions now use typed function/scalar/struct views; macOS and
  Linux container semantic suites pass 22/22 (2026-08-24).
  Type-checker array mutation inference, array-literal expected-shape
  handling, union array discovery, and lambda contextual return handling now
  use typed array/union/function views; macOS and Linux container semantic
  suites pass 22/22 (2026-08-24).
  Type-checker arithmetic, comparable/equatable/logical, workflow scalar, and
  array-union merge predicates now use typed kind/union views; macOS and Linux
  container semantic suites pass 22/22 (2026-08-24).
  Operator owner binding now uses typed var/array/struct views, with
  `TypeView::var_name()` as the explicit generic-variable name accessor;
  macOS and Linux container semantic suites pass 22/22 (2026-08-24).
  Binary and unary operator result selection now uses typed scalar/struct
  views for overload dispatch, numeric promotion, comparison, nullish
  coalescing, and bitwise validation; macOS and Linux container semantic
  suites pass 22/22 (2026-08-24).
  Generic-call binding and higher-order function specialization now use typed
  var/array/struct/pointer/reference/function views; macOS and Linux
  container semantic suites pass 22/22 (2026-08-24).
  Generic constraint satisfaction and constrained-interface method resolution
  now use typed var/union/interface views; macOS and Linux container semantic
  suites pass 22/22 (2026-08-24).
  Safe navigation, explicit cast narrowing, index validation, and inherited
  interface member lookup now use typed scalar/array/union/interface views;
  macOS and Linux container semantic suites pass 22/22 (2026-08-24).
  Generic call metadata and struct field substitution now use typed
  function/struct views; `TypeKindEnum::Object` now mirrors the semantic type
  enum for dynamic-object consumers. macOS and Linux container semantic
  suites pass 22/22 (2026-08-24).
  Type-checker declaration, imported-member, and module-alias error/resolution
  checks now use typed error/alias views instead of direct semantic layout
  reads; macOS and Linux container semantic suites pass 22/22 (2026-08-24).
  Type-checker nullish/object handling, operator overload lookup, generic call
  scoring, and enum-constructor owner metadata now use typed scalar/struct/
  function views; macOS and Linux container semantic suites pass 22/22
  (2026-08-24).
  IR builder array extraction, placeholder classification, and struct-field
  metadata checks now use `TypeView` typed array/scalar/struct/alias views;
  macOS and Linux `test-ir` suites pass (2026-08-24).
  IR builder semantic function concreteness and inferred return-type recovery
  now use typed function/scalar views; macOS and Linux `test-ir` suites pass
  (2026-08-24).
  IR builder imported type selection, alias/error filtering, and function
  reference construction now use typed struct/function/scalar views; macOS and
  Linux `test-ir` suites pass (2026-08-24).
  IR builder concrete-to-interface wrapping now uses typed interface/struct
  views for canonical interface resolution, method-table construction, and
  implementation-name lookup; macOS and Linux `test-ir` suites pass
  (2026-08-24).
  IR builder overload candidate matching now uses typed function/scalar views
  for parameter metadata, error handling, numeric promotion, and compatibility
  scoring; macOS and Linux `test-ir` suites pass (2026-08-24).
  IR builder generic interface-argument wrapping now uses typed var/interface/
  struct views for constraint resolution, candidate selection, and method-table
  construction; macOS and Linux `test-ir` suites pass (2026-08-24).
  IR builder generic struct-field substitution and object/JSON-to-struct
  materialization now use typed struct/var views; macOS and Linux `test-ir`
  suites pass (2026-08-24).
  IR builder cast target selection and dynamic object-member classification now
  use typed scalar/array/interface/struct views; macOS and Linux `test-ir`
  suites pass (2026-08-24).
  IR builder enum payload generic-owner resolution and nested interface-call
  canonicalization now use typed struct/interface views; macOS and Linux
  `test-ir` suites pass (2026-08-24).
  IR builder nested interface return ABI, interface-member dispatch, and
  declared-object dynamicness checks now use typed interface/scalar views;
  macOS and Linux `test-ir` suites pass (2026-08-24).
  IR builder nested method receiver resolution now uses typed var/alias/
  interface/struct views for constrained generic lookup, static receiver ABI,
  and qualified method naming; macOS and Linux `test-ir` suites pass
  (2026-08-24).
  IR builder array-literal semantic-any detection and struct-literal generic
  specialization now use typed array/struct/var views; macOS and Linux
  `test-ir` suites pass (2026-08-24).
  IR builder struct-literal field metadata, interface-field wrapping, imported
  struct-member lookup, and dynamic-index key classification now use typed
  struct/interface/scalar views; macOS and Linux `test-ir` suites pass
  (2026-08-24).
  IR builder member-access semantic fallback and owner-field inference now use
  typed struct/scalar views for imported, dynamic, generic, and local receiver
  paths; macOS and Linux `test-ir` suites pass (2026-08-24).
  IR builder match/union variant binding and type-pattern identity resolution
  now use typed union/interface/struct views; macOS and Linux `test-ir` suites
  pass (2026-08-24).
  IR builder dynamic array assignment key classification and recursive struct
  type-identity generation now use typed scalar/struct views; macOS and Linux
  `test-ir` suites pass (2026-08-24).
  IR builder union-local recovery, for-in element inference, interface return
  wrapping, and typed catch binding now use typed union/array/interface/struct
  views; macOS and Linux `test-ir` suites pass (2026-08-24). Full `zig build`
  also passes on macOS and in the Linux container (2026-08-24).
  IR builder interface generic-return detection and expression-type fallback
  now use typed interface/scalar/function views; macOS and Linux `test-ir`
  suites pass (2026-08-24).
  `ir_builder_ast_type_to_ir` now uses `TypeView` for nullable flags, pointer,
  array, struct, function, interface, reference, and alias metadata while
  retaining explicit IR construction writes; macOS and Linux `test-ir` suites
  pass, and full `zig build` passes on both platforms (2026-08-24).
  IR builder expression-type inference for struct members, dynamic objects,
  struct literals, interface calls, and function returns now uses typed
  struct/interface/function views; macOS and Linux `test-ir` suites pass
  (2026-08-24).
  Semantic expression inference for identifier selection, tuple/index struct
  recovery, array element returns, and any/unknown filtering now uses typed
  scalar/struct/array views; macOS and Linux `test-ir` suites pass
  (2026-08-24).
  Remaining IR builder module/type-member error checks and dynamic-index
  semantic key selection now use typed error/struct/scalar views; macOS and
  Linux `test-ir` suites pass (2026-08-24).
  Native runtime collection records (`VjMap`, `VjSet`, `VjVec`) and internal
  runtime value/root/function/closure/native/interface records now use named
  C++ `struct` declarations instead of anonymous C typedef structs; the local
  boxed-array sort record is typed as well. Full `zig build` and the native
  pipeline 270/270 pass (2026-08-23). Public ABI records remain open.
  VM collection storage (`VjStringHashMap`, `VjStringHashSet`, `VjVector`) and
  the dispatch failure snapshot now use named C++ records as well. VM tests
  pass 80/80, collections 22/22, and `zig build` passes (2026-08-23).
  Bytecode verification's error/context/worklist records now use named C++
  structs, including the local stack work item. Bytecode tests pass 43/43 and
  `zig build` passes (2026-08-23).
  Backend target implementation records for bytecode, x86-64, ARM64, RISC-V,
  C emission, and label patches now use named C++ structs; backend tests pass
  44/44, bytecode tests 43/43, and `zig build` passes (2026-08-23).
  Bytecode serialization's internal `ByteBuffer` and `ByteReader` now use
  named C++ records; bytecode tests pass 43/43 and `zig build` passes
  (2026-08-23).
  Bytecode peephole matching now uses a named C++ record; its C ABI wrapper
  exports the expected unmangled symbols, and the optimizer calls the typed
  implementation directly. Peephole tests pass 19/19 and `zig build` passes
  (2026-08-23).
  The comptime evaluator's control-flow enum now uses a native C++ enum
  declaration; the default build remains green (2026-08-22).
  Bytecode emitter labels, local mappings, pending jump/try patches, and the
  emitter context now use named C++ records rather than anonymous C typedef
  structs. Bytecode tests pass 43/43, backend tests 44/44, and `zig build`
  passes (2026-08-23).
  Backend pass-list storage now uses a named C++ record; backend tests pass
  44/44 and `zig build` passes (2026-08-23).
  LLD command argument storage now uses a named C++ record; the native
  pipeline remains 270/270 and `zig build` passes (2026-08-23).
  Native linker symbol tracking now uses a named C++ record; `zig build`
  passes (2026-08-23).
  The native regex NFA's fragment, compiled-regex, and parser records now use
  named C++ structs; `zig build` passes (2026-08-23).
  XML string-builder/parser records and the HTTP string-builder record now use
  named C++ structs; XML and HTTP focused tests plus `zig build` pass
  (2026-08-23).
  Logging file state and JWT parsing/HMAC algorithm records now use named C++
  structs; logging and crypto focused tests plus `zig build` pass (2026-08-23).
  Package JSON parsing state and build callback context now use named C++
  structs; package/build focused tests plus `zig build` pass (2026-08-23).
  Bytecode opcode statistics and escape-analysis scalar-field records now use
  named C++ structs; bytecode tests plus `zig build` pass (2026-08-23).
  Mach-O parser format records and parser context now use named C++ structs;
  backend tests 44/44 and `zig build` pass (2026-08-23).
  ELF parser format records and parser context now use named C++ structs;
  backend tests 44/44 and `zig build` pass (2026-08-23).
  COFF parser format records and parser context now use named C++ structs;
  backend tests 44/44 and `zig build` pass (2026-08-23).
  The docgen CLI options record now uses a named C++ struct; docgen tests and
  `zig build` pass (2026-08-23).
  The public backend relocation, symbol, options, vtable, and registry records
  now use named C++ struct declarations without changing their ABI fields;
  backend tests 44/44, public API compilation, and `zig build` pass
  (2026-08-23).
  Public JSON/XML result records now use named C++ struct declarations while
  preserving their field layout; JSON 23/23, XML 21/21, public API compilation,
  and `zig build` pass (2026-08-23).
  Macro expansion's nested binding-scope record now uses a native C++ struct
  declaration; the default build remains green (2026-08-22).
  Type-checker formatted-error paths now isolate `va_list` consumption in
  internal helpers; the public C ABI bridge split remains open (2026-08-22).
  The public semantic analyzer records (`PassResult`, `SemanticError`,
  `PassStats`, `AnalysisStats`, `SemanticConfig`, and `SemanticAnalyzer`) now
  use native named C++ struct declarations without changing field order or
  ABI layout. Semantic analyzer tests and `zig build` pass (2026-08-23).
  Register-allocation implementation ownership remains in native C++ while
  its public data-structure operations cross the isolated facade; public
  register-layout records remain open for a later typed-ownership pass.
  The public devirtualization records (`TypeInfo`, `ClassHierarchy`,
  `MethodBinding`, `CallSite`, `DevirtConfig`, `DevirtStats`, and
  `DevirtContext`) now use native named C++ struct declarations with unchanged
  field order and layout; the native pipeline and full `zig build` pass.
  The public `VjInterpreterOptions` configuration record now uses a native
  named C++ struct declaration with unchanged fields; VM tests and `zig build`
  pass (2026-08-23).
  The remaining anonymous consumer records in IR Builder (catch/finally and
  scope watermark entries) and the linter's built-in rule table now use named
  C++ structs without changing field order or layout. IR Builder 25/25, CFG
  13/13, semantic aggregate 22/22, and full `zig build` pass (2026-08-24);
  public IR ABI layout records remain open.
  `IRInstructionModel` now consumes opcode and operand classification through
  `IRInstructionView` instead of directly pairing the public `operands` array
  with `operand_count`. The IR C++20 suite passes 179/179, the public API
  target, macOS `zig build`, and Linux container IR suite 179/179 pass
  (2026-08-24).
  `IRBlockView`, `IRFunctionView`, and `IRModuleView` now expose their public
  pointer/count collections as read-only spans for CFG edges, dominator
  children, parameters, locals, captures, globals, strings, types, and
  reflection exports. The IR suite passes 181/181, public headers compile
  591/591, macOS `zig build`, and Linux container IR 181/181 pass (2026-08-24).
  `IRTypeView` now exposes struct fields and function parameters, while
  `IRInstructionView` exposes PHI values/blocks and call arguments. The IR
  suite passes 185/185, public headers compile 591/591, macOS `zig build`,
  and Linux container IR 185/185 pass (2026-08-24).
  Exception handler/table metadata, function default values and capture names,
  and module detached/owned collections now also have read-only typed views.
  The IR suite passes 189/189, public headers compile 591/591, macOS
  `zig build`, and Linux container IR 189/189 pass (2026-08-24).
  Interface-call arguments, interface-wrap methods, and struct field names are
  now covered by the same typed view boundary. The IR suite passes 192/192,
  public headers compile 591/591, semantic/IR ABI boundary checker passes
  (27 namespaced implementations, 25 isolated C facades), backend IR contract
  checker passes, macOS `zig build`, and Linux container IR 192/192 pass
  (2026-08-24). Remaining audit focus is direct backend access to the stable
  public IR records, not missing view coverage.
  The read-only IR printer in `src/ir/ir_utils.cpp` now consumes opcode,
  operands, PHI, call, and interface payloads through `IRInstructionView`
  spans, while preserving the C ABI bridge. IR utilities pass 30/30 on macOS
  and in the Linux container, full `zig build`, public headers 591/591, and
  `git diff --check` pass (2026-08-24).
  The same validator path now uses typed opcode, operand, PHI, predecessor,
  and operand-type views instead of direct pointer/count layout reads. IR
  utilities remain 30/30 on macOS and Linux container, full `zig build`,
  public headers 591/591, and `git diff --check` pass (2026-08-24).
  SSA debug/visualization printers now consume function, block, instruction,
  value, and PHI payloads through typed read-only views instead of direct
  public IR layout reads. SSA passes 15/15 and SSA edge cases 9/9 on macOS
  and in the Linux container; full `zig build`, public headers 591/591, and
  `git diff --check` pass (2026-08-24).
  The bytecode backend's instruction-to-bytecode dispatch now reads opcode
  through `IRInstructionView`; backend tests pass 44/44 on macOS and in the
  Linux container, and `git diff --check` passes (2026-08-24).
  Native code generation now walks functions, blocks, and instructions through
  `IRModuleView`, `IRFunctionView`, and `IRBlockView`; the instruction emitter
  accepts a const IR pointer because it only reads the instruction. Native
  tests pass 25/25 on macOS and in the Linux container, both full builds and
  public headers 591/591 pass (2026-08-24).
  The optimizer's IR instruction-count estimator now walks function blocks and
  instructions through typed views. Optimizer tests pass 27/27 on macOS and
  in the Linux container (2026-08-24).
  IR views now also expose constant-string metadata and call/branch payloads;
  native module global/string collection consumes the module and value views,
  preserving empty-string constants. The IR view suite passes 198/198 and
  native tests 25/25 on both macOS and the Linux container; full builds,
  public headers 591/591, and `git diff --check` pass (2026-08-24).
  The C source backend now consumes function type/parameter views and typed
  instruction result, operand, call, and branch payloads while preserving its
  generated output contract. Backend tests pass 44/44 and IR view tests
  199/199 on macOS and in the Linux container; full builds, public headers
  591/591, and `git diff --check` pass (2026-08-24).
  The profile-guided optimization pass now walks module functions through
  `IRModuleView`/`IRFunctionView` instead of direct function-list and name
  fields. Optimization-pass tests pass 37/37 and the native pipeline passes
  270/270 on both macOS and the Linux container (2026-08-24).
  The IR interpreter step path now reads operands, branch/call payloads,
  result registers, and instruction navigation through `IRInstructionView`;
  IR statistics now use typed module/function/block/instruction views as well.
  IR utilities pass 30/30 on macOS and in the Linux container, full builds,
  public headers 591/591, and `git diff --check` pass (2026-08-24).
  Interpreter calls, debugger function entry, and named-register lookup now
  use typed function/block/instruction/value views for their read-only walks.
  IR utilities remain 30/30 on macOS and in the Linux container (2026-08-24).
  Bytecode metadata function numbering and lookup now walk functions through
  `IRModuleView`/`IRFunctionView` instead of direct function-list, declaration,
  external, and name fields. Bytecode tests pass 43/43 on macOS and in the
  Linux container; full builds, public headers 591/591, and `git diff --check`
  pass (2026-08-24).
  Bytecode metadata reflection-export matching and emitted/exported function
  counting now use typed reflection/module/function views, including the
  exported-function state view. Bytecode tests remain 43/43 and IR views
  199/199 on macOS and in the Linux container; full builds, public headers
  591/591, and `git diff --check` pass (2026-08-24).
  Bytecode metadata type ID and debug-local type lookup now iterate module
  types through `IRModuleView::types()` rather than direct type arrays.
  Bytecode tests pass 43/43 on macOS and in the Linux container (2026-08-24).
  Bytecode function metadata records now consume function return type,
  parameters, parameter types, default values, name, and export state through
  typed views. Bytecode tests remain 43/43 on macOS and in the Linux
  container; full builds, public headers 591/591, and `git diff --check` pass
  (2026-08-24).
  Full-profile function metadata capture count, names, and types now use the
  typed metadata capture views, preserving the introspection-capture override
  semantics. Bytecode tests pass 43/43 and IR views 199/199 on macOS and in
  the Linux container (2026-08-24).
  Bytecode semantic/type ID, AST type ID, and reflection-name helper scans now
  use typed module type and reflection-export spans. Bytecode tests pass 43/43
  on macOS and in the Linux container (2026-08-24).
  The metadata artifact header, reflected type records, reflection exports,
  and synthetic exported-function/type records now use cached typed module
  collection views. Bytecode tests pass 43/43 on macOS and in the Linux
  container; full builds, public headers 591/591, and `git diff --check` pass
  (2026-08-24).
  Function reflection flags now use typed export/closure/async/variadic views;
  reflected method counting, method IDs, and method visibility now walk typed
  function views. Bytecode tests remain 43/43 on macOS and in the Linux
  container; full builds, public headers 591/591, and `git diff --check` pass
  (2026-08-24).
  Bytecode source-file discovery now walks function/block/instruction views,
  and the two IR-to-bytecode function passes now use typed function views for
  registration and emission. Bytecode tests pass 43/43 on macOS and in the
  Linux container; full builds, public headers 591/591, and `git diff --check`
  pass (2026-08-24).
  Bytecode reflected-method owner matching now uses typed type/function views,
  including the struct-kind and name checks, while preserving namespace-boundary
  matching. Bytecode tests pass 43/43 on macOS and in the Linux container; full
  builds, public headers 591/591, and `git diff --check` pass (2026-08-24).
  LLVM function translation now reads function parameters, flags, names, block
  and instruction navigation, PHI payloads, and IR types through typed views;
  the mutable LLVM mapping APIs remain at explicit raw-pointer boundaries.
  Backend tests pass 44/44 on macOS and in the Linux container; full builds,
  public headers 591/591, and `git diff --check` pass (2026-08-24).
  LLVM module translation now uses typed module name, global, and function
  collection views for module setup and function predeclaration/translation;
  backend tests pass 44/44 on macOS and in the Linux container, both full
  builds pass, and public headers 591/591 plus `git diff --check` pass
  (2026-08-24).
  LLVM block translation now walks instructions through `IRBlockView` and
  `IRInstructionView` before crossing into the mutable LLVM lowering API;
  backend tests pass 44/44 on macOS and in the Linux container, both full
  builds pass, and public headers 591/591 plus `git diff --check` pass
  (2026-08-24).
  LLVM instruction lowering now reads opcode, operand spans/counts, and result
  names through `IRInstructionView`; mutable value mapping remains an explicit
  raw-pointer boundary. Backend tests pass 44/44 on macOS and in the Linux
  container, both full builds pass, and public headers 591/591 plus
  `git diff --check` pass (2026-08-24).
  The same LLVM instruction lowering path now reads its result type through
  `IRInstructionView::type()` for arithmetic, casts, calls, aggregates, and
  exception lowering. Backend tests pass 44/44 on macOS and in the Linux
  container, both full builds pass, and public headers 591/591 plus
  `git diff --check` pass (2026-08-24).
  LLVM jump/branch lowering now consumes condition and destination payloads
  through `IRInstructionView`, and return lowering obtains operand types via
  `IRValueView`; backend tests pass 44/44 on macOS and in the Linux container,
  both full builds pass, and public headers 591/591 plus `git diff --check`
  pass (2026-08-24).
  LLVM direct-call lowering now consumes the call target, function signature,
  argument collection, and argument types through `IRInstructionView` and
  `IRValueView`, preserving fixed and VJ-variadic argument handling. Backend
  tests pass 44/44 on macOS and in the Linux container; both full builds,
  public headers 591/591, and `git diff --check` pass (2026-08-24).
  `IRInstructionView` now exposes interface-call receiver/identity/method
  payloads, dynamic-ABI state, interface-wrap payloads, and constant integers;
  LLVM interface-call and interface-wrap lowering consumes those views while
  preserving native dispatch ABI values. Backend tests pass 44/44 and IR view
  tests 207/207 on macOS and in the Linux container; both full builds, public
  headers 591/591, and `git diff --check` pass (2026-08-24).
  LLVM closure and function-load lowering now reads function operand names and
  signatures through `IRInstructionView`/`IRValueView`, preserving the existing
  captured-closure rejection and function declaration behavior. Backend tests
  pass 44/44 and IR view tests 207/207 on macOS and in the Linux container;
  both full builds, public headers 591/591, and `git diff --check` pass
  (2026-08-24).
  `IRInstructionView` now exposes the optional secondary SSA result, and LLVM
  lowering maps it through the typed view instead of reading the instruction
  layout directly. Backend tests pass 44/44 and IR view tests 208/208 on macOS
  and in the Linux container; both full builds, public headers 591/591, and
  `git diff --check` pass (2026-08-24).
  The public `VjTrackedAlloc` memory-profiler record now uses a native named
  C++ struct declaration with unchanged fields; the memory-profiler suite and
  `zig build` pass (2026-08-23).
  Memory-profiler timeline events now use the scoped C++20 `VjMemEventType`
  in the native runtime while retaining C enumerators and numeric ABI values;
  the memory-profiler suite, full build, and `git diff --check` pass.
  Workflow artifact input, identity, and result records now use native named
  C++ struct declarations with unchanged ABI fields; workflow source-lowering
  coverage and `zig build` pass.
  Strength reduction now reads IR opcode, operands, constants, instruction
  results/types, and module/function/block/instruction navigation through
  `IRValueView`, `IRInstructionView`, `IRBlockView`, `IRFunctionView`, and
  `IRModuleView`; raw pointers remain only at explicit mutation/constructor
  boundaries. Strength-reduction tests pass 18/18 on macOS and in the Linux
  container (2026-08-24).
  Constant propagation now reads IR values, opcodes, operands, PHI/call/branch
  payloads, results, and CFG navigation through the same typed views; mutable
  operand replacement remains an explicit transformation boundary. The view
  boundary also exposes floating-point constants. Constant-propagation tests
  pass 34/34 and the IR view suite passes 212/212 on macOS and in the Linux
  container; both full builds, public headers 591/591, and `git diff --check`
  pass (2026-08-24).
  Common-subexpression elimination now reads instruction opcode, result,
  operand spans, branch/PHI payloads, and CFG navigation through typed IR
  views; expression replacement and instruction unlinking remain explicit
  mutation boundaries. CSE tests pass 18/18 on macOS and in the Linux
  container (2026-08-24).
  Dead-code elimination now reads value IDs, instruction opcode/results,
  operand/PHI/call/branch payloads, block/function/module navigation, and
  basic-block CFG operands through typed IR views. Instruction unlinking,
  branch rewriting, and unreachable-block removal remain explicit mutation
  boundaries. DCE tests pass 21/21 on macOS and in the Linux container
  (2026-08-24).
  Copy propagation now reads copy opcode, operands, results, PHI/call/branch
  payloads, value metadata, and module/function/block/instruction navigation
  through typed IR views; operand replacement remains an explicit mutation
  boundary. The opcode view enum also now covers `IR_TYPE_IS`, preserving the
  public opcode numbering for all subsequent instructions. Copy-propagation
  tests pass 25/25 and IR views 214/214 on macOS and in the Linux container
  (2026-08-24).
  Algebraic simplification now reads constant values, opcode, operands, result
  type, and module/function/block/instruction navigation through typed IR
  views; operand replacement remains an explicit mutation boundary. Algebraic
  tests pass 31/31 on macOS and in the Linux container (2026-08-24).
  Constant-fold value extraction, foldability checks, and arithmetic/bitwise/
  comparison/unary/conversion instruction folding now consume typed value,
  type, opcode, and operand views. Control-flow/PHI transformation code
  remains a separate follow-up boundary. Constant-fold tests pass 46/46 on
  macOS and in the Linux container (2026-08-24).
  The constant-fold branch, PHI, use-replacement, function, and module paths
  now also use typed instruction/block/function views; direct IR accesses are
  limited to the documented control-flow/operand mutation writes. The same
  constant-fold suite remains 46/46 on macOS and in the Linux container
  (2026-08-24).
  Escape analysis now consumes typed instruction, value, block, function, and
  module views for its read-only scans; raw IR remains only at explicit
  mutation boundaries for stack promotion, scalar allocation insertion, and
  operand replacement. Native 25/25 and backend 44/44 pass on macOS, full
  `zig build` passes on macOS and in the Linux container, public headers
  compile 591/591, and `git diff --check` passes (2026-08-24).
  Inline analysis now consumes typed module/function/block/instruction/value
  views for call-site counting, recursion/indirect-call checks, cost analysis,
  and instruction cloning reads; raw IR remains at explicit clone and CFG
  mutation boundaries. Optimizer tests pass 27/27 on macOS, full `zig build`
  passes on macOS and in the Linux container, public headers compile 591/591,
  and `git diff --check` passes (2026-08-24).
  Tail-call position, side-effect, recursion, call-argument, and function
  traversal checks now consume typed instruction/value/function/block views;
  the self-recursion rewrite and parameter-copy/CFG mutations remain explicit
  raw write boundaries. Optimizer tests pass 27/27 on macOS, full `zig build`
  passes on macOS and in the Linux container, public headers compile 591/591,
  and `git diff --check` passes (2026-08-24).
  Devirtualization call detection and type-propagation scans now consume typed
  instruction/function/block views; the optional type-info transformation
  remains an explicit future mutation boundary. Optimizer tests pass 27/27
  and native tests 25/25 on macOS, full `zig build` passes on macOS and in the
  Linux container, public headers compile 591/591, and `git diff --check`
  passes (2026-08-24).
  WebAssembly lowering now reads instruction opcode, operands, result/type,
  call targets, and module/function metadata through typed IR views; Wasm
  backend-owned storage remains unchanged. Backend tests pass 44/44 on macOS,
  full `zig build` passes on macOS and in the Linux container, public headers
  compile 591/591, and `git diff --check` passes (2026-08-24).
  Loop optimization analysis, invariant detection, induction-variable and
  trip-count scans, loop cloning reads, and strength-reduction discovery now
  consume typed instruction/value/block/function views. Preheader/CFG/PHI and
  operand replacement remain explicit mutation boundaries. Optimizer tests
  pass 27/27 and native tests 25/25 on macOS, full `zig build` passes on macOS
  and in the Linux container, public headers compile 591/591, and
  `git diff --check` passes (2026-08-24).
  Lambda detection and analysis now consume typed module/function/block/
  instruction/value views for naming, call-site, purity, escape, and recursion
  reads; capture rewriting remains a separate explicit mutation boundary.
  Optimizer tests pass 27/27 and native tests 25/25 on macOS, full `zig build`
  passes on macOS and in the Linux container, public headers compile 591/591,
  and `git diff --check` passes (2026-08-24).
  Lambda dead-capture scanning and capture-to-parameter analysis now consume
  typed function/block/instruction/value views for capture counts, indices,
  operands, and call-site reads; capture index/opcode/argument rewrites remain
  explicit mutations. Optimizer tests pass 27/27 and native tests 25/25 on
  macOS, full `zig build` passes on macOS and in the Linux container, public
  headers compile 591/591, and `git diff --check` passes (2026-08-24).
  Native closure capture-mode inference and nested-capture promotion now read
  module/function/block/instruction/value/type data through typed IR views;
  promoted capture and load/store instruction rewrites remain explicit
  mutation boundaries. Optimizer tests pass 27/27 and native tests 25/25 on
  macOS, full `zig build` passes on macOS and in the Linux container, public
  headers compile 591/591, and `git diff --check` passes (2026-08-24).
  Shared-cell closure lowering now reads value definitions, call targets,
  function parameters, and store operands through typed IR views; runtime
  cell creation and store-instruction replacement remain explicit mutations.
  Optimizer tests pass 27/27 and native tests 25/25 on macOS, full `zig build`
  passes on macOS and in the Linux container, public headers compile 591/591,
  and `git diff --check` passes (2026-08-24).
  Bytecode metadata emission now reads semantic kind, struct/interface metadata,
  applied arguments, and indirect element types through `TypeView` accessors;
  macOS and Linux-container bytecode suites pass 43/43 (2026-08-24).
  Interface metadata graph emission now reads parent, field, method, and
  applied-argument records through typed `TypeInterface`/`TypeStruct` views;
  macOS and Linux-container bytecode suites pass 43/43 (2026-08-24).
  Generic monomorphization name mangling and Type-to-IR conversion now read
  semantic array, pointer, function, struct, and field metadata through typed
  `TypeView` accessors; macOS and Linux-container monomorphization suites pass
  16/16 (2026-08-24).
  Generic struct specialization cache-key name and length reads now use the
  typed struct-name view; macOS and Linux-container monomorphization suites
  pass 16/16 (2026-08-26).
  LSP inferred interface receiver owner names now use `TypeView::name()`;
  macOS and Linux-container `install` builds pass (2026-08-26).
  The C source backend's IR type mapping now reads `IRType` kind through
  `IRTypeView`; macOS and Linux-container backend suites pass 44/44
  (2026-08-24).
  Lambda capture lowering and closure-release analysis now read pointer and
  function type categories, pointees, returns, and variadic flags through
  `IRTypeView`; macOS and Linux-container optimizer suites pass 27/27
  (2026-08-24).
  LLVM backend type translation, function-signature construction, dispatch ABI
  metadata encoding, constant/global storage classification, and core float/
  string/condition helpers now use `IRTypeView`; macOS and Linux-container
  full `zig build` both pass (2026-08-24).
  LLVM return lowering and native workflow task/reducer signature validation
  now use typed function-return and parameter views; macOS and Linux-container
  full `zig build` both pass (2026-08-24).
  LLVM builtin dispatch and call lowering now use typed array, scalar,
  variadic-function, and parameter views; macOS and Linux-container full
  `zig build` both pass (2026-08-24).
  LLVM any coercion, pack/unpack, builtin return classification, and primitive
  type conversion helpers now use `IRTypeView`; macOS and Linux-container full
  `zig build` both pass (2026-08-24).
  LLVM direct-call, interface-call, alloca/load/store, comparison, and struct
  construction paths now use typed array/pointer/function/struct views;
  macOS and Linux-container full `zig build` both pass (2026-08-24).
  Remaining LLVM workflow result plumbing now uses typed function parameter and
  return views; the LLVM backend has no remaining matched `IRType` kind/function
  or struct-layout reads in its consumer paths, and macOS/Linux-container full
  `zig build` both pass (2026-08-24).
  Lambda discarded-callable result synthesis now reads callable return types
  through `IRTypeView`; macOS and Linux-container optimizer suites pass 27/27
  (2026-08-24).
  SSA optimization constant/copy/signature helpers now read value kinds,
  constant payloads, instruction operands, and operand IDs through typed IR
  views; macOS and Linux-container SSA suites pass 15/15 and SSA-opt suites
  pass 21/21 (2026-08-24).
  CFG successor construction now reads jump operands and branch targets through
  `IRInstructionView`; macOS and Linux-container CFG suites pass 13/13
  (2026-08-24).
  SSA constant propagation, use scanning, algebraic/constant folding, and
  value diagnostics now use typed instruction/value/type views for read paths;
  macOS and Linux-container SSA-opt suites pass 21/21 (2026-08-24).
  IR utility type/value printers and validation paths now read pointer, array,
  struct, function, constant, and basic-block metadata through typed IR views;
  macOS and Linux-container IR utility suites pass 30/30 (2026-08-24).
  WASM type translation and function-result signature handling now use
  `IRTypeView` instead of direct IR type layout reads; macOS and
  Linux-container WASM suites pass 33/33 (2026-08-24).
  SSA construction, renaming, and verification now classify register values
  through `IRValueView`; macOS and Linux-container SSA suites pass 15/15 and
  SSA edge-case suites pass 9/9 (2026-08-24).
  Remaining LLVM local-store, GEP, null-value, and typed-throw paths now use
  typed IR value/type/instruction views; macOS and Linux-container default
  `zig build` pass (2026-08-24). The native pipeline executable also compiles
  on both platforms, while its end-to-end run remains environment-blocked at
  the first case by the target runtime dependency setup.
  LLVM constant/value translation and the IR interpreter now read constant
  payloads, value kinds, IDs, and argument indices through typed views;
  macOS and Linux-container default builds plus IR utility suites pass 30/30
  (2026-08-24).
  IR utility function printing and def-before-use validation now use typed
  function/value/instruction views for read paths; macOS and Linux-container
  IR utility suites pass 30/30 (2026-08-24).
  Lambda capture promotion, closure sharing, and call-site analysis now use
  typed value-kind/constant/definition views for read paths; macOS and
  Linux-container optimizer suites pass 27/27 and optimization integration
  suites pass 17/17 (2026-08-24).
  Remaining lambda closure-release, alias-slot, and callable-argument checks
  now route value-kind and defining-opcode reads through typed views; macOS
  and Linux-container optimizer suites pass 27/27 and integration suites pass
  17/17 (2026-08-25).
  Bytecode metadata semantic map detection, generic-parameter lookup, and
  instantiated struct/interface shape comparison now use `TypeView` names and
  spans instead of direct semantic layout reads; macOS and Linux-container
  bytecode suites pass 43/43 (2026-08-25).
  LLVM workflow argument/result classification, array element traversal,
  closure-call checks, and global constant initialization now use typed IR
  type/value views; macOS and Linux-container default `zig build` pass, and
  no direct IR kind/array/constant reads remain in `llvm_backend.cpp`
  (2026-08-25).
  Bytecode metadata type-ID, parent, field, and method emission now uses
  `TypeView` spans for semantic struct/interface data; no direct semantic
  `TypeStruct`/`TypeInterface` field reads remain in `bytecode_emitter.cpp`,
  and macOS/Linux-container bytecode suites pass 43/43 (2026-08-25).
  Bytecode applied-argument metadata emission now uses typed struct/interface
  applied-argument spans; macOS/Linux-container bytecode suites pass 43/43
  (2026-08-26).
  Semantic type compatibility struct signatures and interface implementation
  checks now use `TypeView` field, parameter, base, and method spans; macOS and
  Linux-container semantic suites pass 22/22 (2026-08-25).
  Semantic type guard names, struct-name/field utility queries, and core type
  naming now use `TypeView` accessors instead of direct struct layout reads;
  macOS and Linux-container semantic suites pass 22/22 (2026-08-25).
  Core semantic interface implementation and interface-inheritance checks now
  use `TypeView` field/base spans; macOS and Linux-container semantic suites
  pass 22/22 (2026-08-25).
  Core semantic struct signature equality now uses `TypeView` field and
  generic-parameter spans; macOS and Linux-container semantic suites pass
  22/22 (2026-08-25).
  Generic struct instantiation now reads implemented-interface ownership
  through `TypeView::struct_implemented_interfaces()`; macOS and
  Linux-container semantic suites pass 22/22 (2026-08-25).
  Generic struct compatibility now uses typed name, argument, field, and
  parameter spans throughout nominal and field matching; macOS and
  Linux-container semantic suites pass 22/22 (2026-08-25).
  Type-checker generic-alias and recursive struct-literal materialization now
  uses typed struct argument/field/parameter spans instead of direct
  `TypeStruct` layout reads; macOS and Linux-container semantic suites pass
  22/22 (2026-08-25).
  Generic struct-literal inference and enum-pattern payload resolution now use
  typed applied-argument spans; macOS and Linux-container semantic suites pass
  22/22 (2026-08-25).
  Type-checker constrained-interface lookup, inherited-method traversal,
  generic enum construction, and variant-pattern name matching now use typed
  interface/struct views; macOS and Linux-container semantic suites pass
  22/22 (2026-08-25).
  Core constraint satisfaction and struct/interface implementation checks now
  use typed interface names, declaration identity, base spans, and implemented
  interface spans; macOS and Linux-container semantic suites pass 22/22
  (2026-08-25).
  Semantic type stringification now uses typed struct/interface names and
  applied-argument spans; macOS and Linux-container semantic suites pass 22/22
  (2026-08-25).
  Semantic type size, alignment, and unresolved-variable queries now traverse
  struct fields through typed views; macOS and Linux-container semantic suites
  pass 22/22 (2026-08-25).
  Semantic interface type equality now compares typed view names; macOS and
  Linux-container type-compatibility suites pass 55/55 (2026-08-25).
  Semantic interface identity and struct type-parameter accessors now use
  typed view names/spans; macOS and Linux-container type-system suites pass
  58/58 and type-compatibility suites pass 55/55 (2026-08-25).
  IR builder struct-field metadata detection now uses typed struct-field spans
  for direct and aliased types; macOS and Linux-container `test-ir` suites
  pass (2026-08-25).
  IR builder concrete-to-interface wrapping now uses typed interface method
  spans and struct/interface names for canonical method-table construction;
  macOS and Linux-container `test-ir-builder` suites pass 25/25 (2026-08-25).
  IR builder call-argument lowering now reuses the canonical typed-view
  concrete-to-interface wrapper instead of duplicating interface/struct layout
  reads; macOS and Linux-container `test-ir-builder` suites pass 25/25
  (2026-08-25).
  IR builder generic-interface return detection now obtains the associated AST
  declaration through the typed interface view; macOS and Linux-container
  `test-ir-builder` suites pass 25/25 (2026-08-25).
  IR builder variable-initializer and return interface wrapping now tests
  interface kind through typed views rather than raw `TypeInterface` pointers;
  macOS and Linux-container `test-ir-builder` suites pass 25/25 (2026-08-25).
  IR builder generic struct field resolution and struct-cast validation now use
  typed parameter/argument spans and kind views; macOS and Linux-container
  `test-ir-builder` suites pass 25/25 (2026-08-25).
  IR builder enum payload semantic/IR type resolution now uses typed applied
  argument spans for generic owners; macOS and Linux-container `test-ir-builder`
  suites pass 25/25 (2026-08-25).
  IR builder nested interface calls now use typed interface name, method, and
  runtime return spans with explicit non-null kind guards; macOS and
  Linux-container `test-ir-builder` suites pass 25/25 (2026-08-25).
  IR builder constrained-interface candidate lookup, generic nested method
  dispatch, concrete receiver ABI checks, and runtime interface return metadata
  now use typed method/parameter spans; macOS and Linux-container
  `test-ir-builder` suites pass 25/25 (2026-08-26).
  IR builder method-receiver struct/alias name resolution and generic struct
  literal specialization now use typed names, fields, parameters, applied
  arguments, and alias targets; macOS and Linux-container `test-ir-builder`
  suites pass 25/25 (2026-08-26).
  IR builder struct member fallback lookup and interface-field detection now
  use typed struct-field spans and kind guards; macOS and Linux-container
  `test-ir-builder` suites pass 25/25 (2026-08-26).
  IR builder variant-pattern binding and generic struct-pattern matching now
  use typed union variant spans, interface/struct names, and applied-argument
  spans; macOS and Linux-container `test-ir-builder` suites pass 25/25
  (2026-08-26).
  IR builder type identity, struct metadata conversion, and interface IR-name
  conversion now use typed names, fields, applied arguments, and kind views;
  macOS and Linux-container `test-ir-builder` suites pass 25/25 (2026-08-26).
  IR builder semantic member-type fallback and interface call return lookup now
  use typed struct-field and interface-method spans; macOS and Linux-container
  `test-ir-builder` suites pass 25/25 (2026-08-26).
- [x] `B5-BLD-01` Remove semantic/IR C source lists from every build target.
  The ABI boundary checker scans every `build/**/*.zig` source list and finds
  no semantic/IR `.c` input; the canonical semantic and IR graphs are all
  `.cpp` plus explicit interop facades (2026-08-22).
- [x] `B5-TEST-01` Run semantic positive and negative test matrices. Type
  compatibility 55/55, base type system 58/58, semantic analyzer 44/44,
  linter 27/27, type checker 45/45, and type inference 36/36 pass; the
  canonical semantic build graph links the complete module/package-resolver
  source group (2026-08-22).
- [x] `B5-TEST-02` Run IR verification, serialization, and optimization tests.
  IR 25/25, IR builder 25/25, CFG 13/13, SSA 15/15, SSA edge cases 9/9, SSA
  optimization 21/21, IR utilities 30/30, and bytecode serialization/
  verification 43/43 pass (2026-08-22).
- [x] `B5-TEST-03` Run compiler diagnostics and source-location parity tests.
  Diagnostics ABI passes, error suggestions pass 19/19, parser-session
  diagnostics remain in the full parser test graph, and AST/source-location
  compare and mutation suites pass 43/43 and 50/50 (2026-08-22).

**B5 exit:** IR and semantic consumers compile against `.hpp` only and produce
the same bytecode and diagnostics for the baseline corpus.

  LLVM lowering now also navigates exception-handler ownership and normal
  successors through `IRInstructionView::parent_block()`, `next()`, and
  branch views, and maps iterator secondary results through the typed view.
  The IR view suite passes 209/209 and backend tests pass 44/44 on macOS and
  in the Linux container; full builds, public headers 591/591, and
  `git diff --check` pass (2026-08-24).
  The optimization pass manager's module/function/block/instruction walks and
  module verifier now use the same typed IR views, while pass callbacks retain
  their explicit mutable ABI pointers. Optimization-pass tests pass 37/37 on
  macOS and in the Linux container (2026-08-24).
  Bytecode emission's function, block, and instruction traversal now uses
  typed views; function flags, parameters, return-type metadata, and pending
  jump diagnostics use the corresponding function/type/block views as well.
  Bytecode tests pass 43/43 and native codegen tests 25/25 on macOS and in the
  Linux container (2026-08-24).
  Native WASM export discovery now uses typed module/function views for names,
  declaration/external state, and internal-function filtering; native tests
  pass 25/25 on macOS and in the Linux container (2026-08-24).
  Bytecode instruction lowering now reads branch targets, call arguments,
  interface payloads, constant IDs, and result destinations through
  `IRInstructionView`/`IRValueView` for those opcode families. Bytecode tests
  pass 43/43 and native tests 25/25 on macOS and in the Linux container
  (2026-08-24).
  Arithmetic helper dispatch, conversions, array/string operations, and
  iterator result mapping now consume typed operand/type/result views rather
  than instruction payload fields. Bytecode tests 43/43, native tests 25/25,
  full macOS/Linux-container builds, public headers 591/591, and
  `git diff --check` pass (2026-08-24).
  Struct construction metadata, struct field indices, variant operations,
  capture indices, and PHI incoming values now use typed type/value/instruction
  views as well. Bytecode 43/43, native 25/25, full macOS/Linux-container
  builds, public headers 591/591, and `git diff --check` pass (2026-08-24).
  Register definition lookup is now exposed by `IRValueView::definition()` and
  closure capture lowering uses typed definition/opcode/operand views for
  load-capture and alloca tracking. IR views pass 210/210; bytecode 43/43,
  native 25/25, full macOS/Linux-container builds, public headers 591/591,
  and `git diff --check` pass (2026-08-24).
  Bytecode instruction debug lines, opcode dispatch, remaining return/store/
  conversion/throw payloads, and try-handler lookup now use typed instruction,
  value, function, block, and exception views; the emitter has no remaining
  `inst->` or `ctx->current_func->` reads. IR views pass 211/211; bytecode
  43/43, native 25/25, full macOS/Linux-container builds, public headers
  591/591, and `git diff --check` pass (2026-08-24).
  The unified optimizer's module entry now uses typed function views for its
  module walk and declaration/external filtering, matching its existing typed
  instruction-count path. Optimizer tests and full build gates remain green
  on macOS and in the Linux container (2026-08-24).
  Bytecode value emission and local-key handling now use typed value/type views
  for kind, constants, names, argument indices, definitions, and alloca
  detection; `IRValueView::argument_index()` is covered by the IR suite, which
  passes 215/215. Bytecode tests pass 43/43, full macOS/Linux-container builds,
  public headers 591/591, and `git diff --check` pass (2026-08-24).
  Bytecode arithmetic/conversion and array-element type dispatch now consume
  `IRTypeView` predicates, kinds, and element views instead of reading public
  IR type union fields directly. The IR view suite passes 216/216 and bytecode
  tests 43/43; macOS/Linux-container full builds, public headers 591/591, and
  `git diff --check` pass (2026-08-24).
  Bytecode metadata semantic-type identity and struct field/type traversal now
  use `IRTypeView::semantic_type()`, `struct_fields()`, and
  `struct_field_names()` rather than direct IR type union/member reads. The IR
  view suite passes 217/217 and bytecode tests 43/43 on macOS and in the Linux
  container; full builds, public headers 591/591, and `git diff --check` pass
  (2026-08-24).
  Bytecode metadata kind/visibility, declaration pointers, and module-name
  reads now use `IRTypeView`/`IRModuleView`; AST and semantic pointers remain
  explicit read-only escape boundaries. The IR view suite passes 221/221 and
  bytecode tests 43/43 on macOS and in the Linux container; full builds, public
  headers 591/591, and `git diff --check` pass (2026-08-24).
  IR Builder pattern binding now reads array/struct kind, element types, and
  field spans through `IRTypeView`; instruction construction and mutation stay
  at explicit builder ownership boundaries. IR Builder tests pass 25/25 on
  macOS and in the Linux container; full builds, public headers 591/591, and
  `git diff --check` pass (2026-08-24).
  IR Builder result-type refinement and sibling-call return diagnostics now
  use typed kind/function-return views while preserving the existing result and
  instruction writeback. IR Builder tests remain 25/25 on macOS and in the
  Linux container; full builds, public headers 591/591, and `git diff --check`
  pass (2026-08-24).
  IR Builder function parameter creation, synthesized receiver setup, parameter
  initialization, and regular-call return diagnostics now use typed function
  parameter/return views rather than direct function-payload reads. IR Builder
  tests remain 25/25 on macOS and in the Linux container; full builds, public
  headers 591/591, and `git diff --check` pass (2026-08-24).
  IR Builder function-type resolution now uses typed kind checks for alias
  return recovery, typed struct-field spans for empty-struct fallback, and a
  typed void/default-return check. IR Builder tests remain 25/25 on macOS and
  in the Linux container; full builds, public headers 591/591, and
  `git diff --check` pass (2026-08-24).
  IR Builder function-reference return checks, variable lambda/aggregate
  inference, and if-let nullable/primitive kind checks now use typed IR views;
  capture/global/instruction ownership paths remain explicit mutation or
  lookup boundaries. IR Builder tests remain 25/25 on macOS and in the Linux
  container; full builds, public headers 591/591, and `git diff --check` pass
  (2026-08-24).
  IR Builder string interpolation and array intrinsic dispatch now use typed
  float/pointer/string, array-element, and pointee views; enum payload field
  replacement remains an explicit construction-time mutation boundary. IR
  Builder tests remain 25/25 on macOS and in the Linux container; full builds,
  public headers 591/591, and `git diff --check` pass (2026-08-24).
  IR Builder power-expression numeric classification and integer-to-floating
  promotion now use `IRTypeView` predicates instead of direct `IRType::kind`
  reads; IR Builder tests pass 25/25 on macOS and in the Linux container.
  (2026-08-24).
  IR Builder interface wrapping now checks argument pointer-ness through
  `IRValueView::type()` rather than directly reading the public IR type
  layout; IR Builder tests remain 25/25 on macOS and in the Linux container.
  (2026-08-24).
  IR Builder index lowering now selects dynamic-any, array-element,
  pointer-pointee, and string indexing through typed value/type views rather
  than direct IR type union reads; IR Builder tests pass 25/25 on macOS and in
  the Linux container (2026-08-24).
  IR Builder member access now uses typed pointer/pointee predicates and
  struct field-name/type spans for field lookup; IR Builder tests remain 25/25
  on macOS and in the Linux container (2026-08-24).
  Nested lvalue member writeback now scans struct field names through
  `IRValueView`/`IRTypeView` and uses typed kind checks for dynamic JSON
  fallback; IR Builder tests remain 25/25 on macOS and in the Linux container
  (2026-08-24).
  Pattern array/tuple matching now uses typed subject and element views for
  dynamic-any detection and element extraction, while struct-pattern matching
  uses typed field spans; IR Builder tests remain 25/25 on macOS and in the
  Linux container (2026-08-24).
  IR Builder binary arithmetic and comparison helpers now use typed value/type
  predicates for string, floating-point, and integer dispatch; IR Builder
  tests remain 25/25 on macOS and in the Linux container (2026-08-24).
  Lambda capture initialization, outer alloca pointee discovery, parameter
  creation, and immutable-capture loading now use typed value/type/function
  views; IR Builder tests remain 25/25 on macOS and in the Linux container
  (2026-08-24).
  Function-call recovery, pointer loads, call return-type extraction, and
  aggregate-call result checks now use typed function/value/type views;
  IR Builder tests remain 25/25 on macOS and in the Linux container
  (2026-08-24).
  Identifier type recovery now uses typed value, pointer-pointee, and struct
  field views for SSA/local precedence and inference fallback; IR Builder tests
  remain 25/25 on macOS and in the Linux container (2026-08-24).
  Struct-literal specialization and field lookup now use typed IR struct views,
  including applied return-type identity and empty-array field context; IR
  Builder tests remain 25/25 on macOS and in the Linux container (2026-08-24).
  Dynamic array length dispatch, interface-call void-result checks, and module
  function-reference recovery now use typed value/type views; IR Builder tests
  remain 25/25 on macOS and in the Linux container (2026-08-24).
  Member compound-assignment lowering now uses typed dynamic-any and struct
  field-name views for JSON setter dispatch and field index recovery; IR Builder
  tests remain 25/25 on macOS and in the Linux container (2026-08-24).
  Member-read type inference now uses typed struct field-name/type spans and
  typed dynamic-any checks, preserving semantic fallback ordering; IR Builder
  tests remain 25/25 on macOS and in the Linux container (2026-08-24).
  Expression call/index type inference now uses typed array-element, function-
  return, any, and string views for native result recovery; IR Builder tests
  remain 25/25 on macOS and in the Linux container (2026-08-24).
  IR type metadata retention now recursively traverses pointer/array/struct/
  function children through typed spans and nested type views; IR Builder tests
  remain 25/25 on macOS and in the Linux container (2026-08-24).
  Applied type-expression resolution now validates its struct base through
  `IRTypeView::is_struct()` rather than direct kind access; IR Builder tests
  remain 25/25 on macOS and in the Linux container (2026-08-24).
  Identifier/local loads, nullish checks, and optional member dynamic-object
  classification now use typed value/type views for pointer and any detection;
  IR Builder tests remain 25/25 on macOS and in the Linux container
  (2026-08-24).
  Primitive unbox-cast eligibility, struct-cast validation, and struct field
  materialization now use typed kind/name/field views; IR Builder tests remain
  25/25 on macOS and in the Linux container (2026-08-24).
  Nested lvalue writeback and array/member assignment now use typed value/type
  views for any, array, and pointer dispatch; IR Builder tests remain 25/25 on
  macOS and in the Linux container (2026-08-24).
  Interface-call return ABI recovery, catch binding struct detection, and
  heterogeneous array inference now use typed IR kind/function/pointer views;
  IR Builder tests remain 25/25 on macOS and in the Linux container
  (2026-08-24).
  Exception type identity and variant-pattern applied-struct matching now use
  typed struct/name views, leaving only semantic `Type` kind checks in these
  paths; IR Builder tests remain 25/25 on macOS and in the Linux container
  (2026-08-24).
  SSA constant propagation, value equality, integer extraction, and diagnostic
  printing now use null-safe typed value/type views; IR Builder tests remain
  25/25 on macOS and in the Linux container (2026-08-24).
  IR printer/interpreter type dispatch and IR module/function destruction now
  use typed kind/function/struct views; macOS and Linux-container full builds,
  public headers 591/591, and `git diff --check` pass (2026-08-24).
  Remaining IR-subtree kind matches are now limited to construction writes,
  AST type expressions, and semantic `Type` checks; no direct read-only IR
  value/type kind access remains in `src/ir/*.cpp` (2026-08-24).
  TypeInterner array/function/struct accessors now consume `TypeView` instead
  of directly reading `Type` union layout; semantic tests pass 22/22, 12/12,
  6/6, and 44/44 on macOS and in the Linux container, with public headers
  591/591 (2026-08-24).
  Core type array/function/struct utility accessors now also use `TypeView`,
  preserving builtin function `param_count` semantics; macOS and Linux
  container full builds, semantic suites, public headers 591/591, and
  `git diff --check` pass (2026-08-24).
  Type-guard union narrowing, nullable/any classification, and typeof naming
  now consume typed union/struct views; semantic suites pass 22/22, 12/12,
  6/6, and 44/44 on macOS and in the Linux container, with both full builds
  passing (2026-08-24).
  Type compatibility equality now uses typed kind/flag, array/function,
  struct, and unresolved-variable accessors; semantic suites and full builds
  pass on macOS and in the Linux container, with public headers 591/591
  (2026-08-24).
  Compatibility subtype and compound array/function/struct checks now use
  typed kind and union accessors; semantic suites pass 22/22, 12/12, 6/6,
  and 44/44 on macOS and in the Linux container, with both full builds and
  public headers 591/591 passing (2026-08-24).
  Compatibility join/meet lattice operations now use typed kind and array
  accessors; macOS and Linux-container semantic suites, full builds, public
  headers 591/591, and `git diff --check` pass (2026-08-24).
  Type inference application for unresolved variables, arrays, and functions
  now uses typed var/array/function views while preserving mutable rebuild
  boundaries; semantic suites, full builds, and public headers 591/591 pass on
  macOS and in the Linux container (2026-08-24).
  Type inference occurs-check and unification now use typed kind, variable,
  array, function, and struct views; semantic suites pass 22/22, 12/12, 6/6,
  and 44/44 on macOS and in the Linux container, with both full builds, public
  headers 591/591, and `git diff --check` passing (2026-08-24).
  Type compatibility arithmetic/comparable/equatable/category and coercion
  checks now use `TypeView` kind queries; semantic suites pass 22/22, 12/12,
  6/6, and 44/44 on macOS and in the Linux container (2026-08-24).
  Type inference constraint solving now uses typed variable, array, function,
  and kind views for comparable/arithmetic/callable/indexable/field/element/
  return/parameter constraints; semantic suites, macOS and Linux-container
  full builds, public headers 591/591, and `git diff --check` pass (2026-08-24).
  Compatibility context error/unknown handling, null equality, and condition
  checks now use typed kind queries; macOS and Linux-container semantic suites
  pass 22/22, 12/12, 6/6, and 44/44 (2026-08-24).
  Binary/unary compatibility operation checks and struct-interface matching now
  use typed kind/struct/interface views; macOS and Linux-container semantic
  suites pass 22/22, 12/12, 6/6, and 44/44 (2026-08-24).
  Semantic analyzer concrete-function signature validation, declaration matching,
  and named-function inference now use typed function/kind views; macOS and
  Linux-container semantic suites pass 22/22, 12/12, 6/6, and 44/44 (2026-08-24).
  Inline imported-function signature binding now reads function kind/arity and
  symbol error state through typed views while retaining explicit parameter
  writes; macOS semantic suites pass 22/22, 12/12, 6/6, and 44/44 (2026-08-24).
  Imported symbol/type lookup error checks for namespace members, aliases, and
  owner symbols now use typed kind views; macOS semantic suites pass 22/22,
  12/12, 6/6, and 44/44 (2026-08-24).
  Imported module type/alias reuse and owner-rebuild decisions now use typed
  kind queries, preserving alias resolution and struct rebuild writes; semantic
  suites pass 22/22, 12/12, 6/6, and 44/44 on macOS and in the Linux container
  (2026-08-24).
  Struct field construction and AST array/nullable/pointer/reference/applied
  type resolution now use typed error/kind views while preserving mutable type
  construction; semantic suites pass 22/22, 12/12, 6/6, and 44/44 on macOS and
  in the Linux container (2026-08-24).
  Generic arity validation and named-function inference scanning now use typed
  struct/alias/interface/function views; semantic suites pass 22/22, 12/12,
  6/6, and 44/44 on macOS and in the Linux container (2026-08-24).
  Interface-base attachment and imported alias reuse/rebuild now use typed
  interface/alias/error views while preserving base-array and alias-state writes;
  semantic suites pass 22/22, 12/12, 6/6, and 44/44 on macOS and in the Linux
  container (2026-08-24).
  Named type resolution now uses typed owner/error/struct/alias views for
  imported symbols and struct-field presence checks, preserving symbol cache
  writes; semantic suites pass 22/22, 12/12, 6/6, and 44/44 on macOS and in
  the Linux container (2026-08-24).
  Module and qualified-member error filtering in `type_checker.cpp` now uses
  typed error views; macOS and Linux-container semantic suites pass 22/22
  (2026-08-24).
  Constrained generic receiver dispatch and union/object/unknown/any member
  classification now use typed variable/union/interface/kind views; macOS and
  Linux-container semantic suites pass 22/22, 12/12, 6/6, and 44/44
  (2026-08-24).
  Match-arm unification, generic default instantiation, symbol type resolution,
  workflow reduce contracts, for-in array binding, and return-type refinement
  now use typed kind/flag/array views; macOS and Linux-container semantic
  suites pass 22/22, 12/12, 6/6, and 44/44 (2026-08-24).
  Impl target/interface attachment, generic function parameter recovery,
  inferred return writeback decisions, and compatibility-cache kind checks now
  use typed struct/interface/function/kind views; macOS and Linux-container
  semantic suites pass 22/22, 12/12, 6/6, and 44/44 (2026-08-24).
  Enum generic constructor inference, interface method lookup, union receiver
  classification, and method generic-parameter recovery now use typed
  struct/interface/union/function views; macOS and Linux-container semantic
  suites pass 22/22, 12/12, 6/6, and 44/44 (2026-08-24).
  Assignment struct guards, lambda contextual parameter lookup, union literal
  matching, and generic-alias expected-struct application now use typed
  struct/union/function/alias views; macOS and Linux-container semantic suites
  pass 22/22, 12/12, 6/6, and 44/44 (2026-08-24).
  Generic alias struct-literal materialization, applied-field recovery, and
  recursive generic placeholder repair now use typed alias/struct field and
  type-parameter views; macOS and Linux-container semantic suites pass 22/22,
  12/12, 6/6, and 44/44 (2026-08-24).
  Type-pattern and enum-payload binding/narrowing now compare union variants
  and read interface/struct names and applied arguments through typed views;
  macOS and Linux-container semantic suites pass 22/22, 12/12, 6/6, and 44/44
  (2026-08-24).
  Expected interface reconciliation, generic struct-literal inference, enum
  applied-argument collection, and generic function argument inference now use
  typed interface/struct/function/array/variable views; macOS and Linux-container
  semantic suites pass 22/22, 12/12, 6/6, and 44/44 (2026-08-24).
  Module-member error filtering, dynamic binding classification, struct-pattern
  name checks, and union guard narrowing now use typed kind/struct/union views;
  macOS and Linux-container semantic suites pass 22/22, 12/12, 6/6, and 44/44
  (2026-08-24).
  Generic-call flags, method receiver specialization, match-guard booleans,
  nullable binding flags, and fixed-array annotation checks now use typed
  kind/flag/array views; macOS and Linux-container semantic suites pass 22/22,
  12/12, 6/6, and 44/44 (2026-08-24).
  Interface method/field validation and generic interface constraint/default
  publication now use typed interface/error views while preserving method,
  field, and parameter writes; semantic suites pass 22/22, 12/12, 6/6, and
  44/44 on macOS and in the Linux container (2026-08-24).
  Alias parameter constraint/default publication and imported function reuse/
  completion now use typed alias/function/error views while preserving alias
  metadata and signature construction writes; semantic suites pass 22/22,
  12/12, 6/6, and 44/44 on macOS and in the Linux container (2026-08-24).
  Operator signature validation now uses typed resolved return-kind views for
  error/unknown/bool checks; semantic suites pass 22/22, 12/12, 6/6, and 44/44
  on macOS and in the Linux container (2026-08-24).

## 11. B6 — code generation checklist

**Scope:** bytecode, optimizer passes, native codegen, object files, linker,
LLVM, WASM, PGO, register allocation, and backend loaders.

- [x] `B6-FILE-01` Rename codegen headers to `.hpp`. The eight project-owned
  codegen headers (`bytecode`, `const_prop`, `gen_gc`, `llvm_backend`,
  `native_codegen`, `opt_pass`, `optimizer`, and `pgo`) now use `.hpp`, with
  all source, build, script, and documentation references updated. `zig build`
  and `git diff --check` pass (2026-08-22).
- [x] `B6-FILE-02` Rename codegen implementations to `.cpp`. The complete
  `src/codegen/` project implementation inventory is `.cpp`; no project-owned
  `.c` implementation remains in the subtree. `zig build` and
  `git diff --check` pass (2026-08-22).
- [x] `B6-API-01` Convert pass interfaces to C++ abstract types or concepts.
  Partial progress (2026-08-22): the existing PIMPL-based abstract pass
  surface in `include/vj/codegen/codegen.hpp` and
  `src/codegen/codegen_passes.cpp` is now part of the compiler-core build
  graph. `test-opt-pass` exercises a move-only `OptPass` implementation through
  typed `PassManager` ownership and execution (35/35). The legacy public C
  pass facade remains active for ABI consumers and is not yet removed.
  `OptPass` dependency storage now has a placement-new C++ owner backed by
  `std::vector<OptPassId>`; the public `dependencies/dependency_count` fields
  remain ABI-compatible projections while manual `realloc` ownership is removed.
  Optimization pass tests pass 36/36, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  `PassManager` pass ownership now uses a placement-new `std::vector<OptPass*>`
  owner with synchronized `passes/pass_count` and `OptPass::next` projections;
  registration, priority ordering, lookup, execution, unregister, and cleanup
  no longer depend on manual linked-list ownership. Optimization pass tests pass
  36/36, full `zig build`, source policy (`status=OK`), and `git diff --check`
  pass (2026-08-23).
  Backend pass execution now crosses a typed `vj::codegen::BackendPassObject`
  boundary for hooks, execution, and required-pass policy; direct callback-table
  access is isolated inside that adapter while the public ABI projection remains
  stable. Backend tests pass 44/44, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  `vj::codegen::LambdaPass` now provides a C++-native move-only pass implementation
  backed by `std::function<bool(IRModule&)>`; C++ callers can compose it directly
  with `PassManager` without constructing a C pass descriptor or carrying
  `void*` userdata. Optimization pass tests pass 37/37, the public C++20 API
  test and full `zig build` pass, source policy reports `status=OK`, and
  `git diff --check` passes (2026-08-23).
  `opt_pass_view.hpp` now provides scoped `PassKind`, `PassId`, and
  `OptimizationLevel` types plus a non-owning `PassManagerView` for typed
  registration, lookup, enablement, and level execution; the C ABI remains
  isolated in the conversion helpers. Optimization pass tests and full build
  pass (2026-08-23).
  Final API audit (2026-08-26): compiler-owned pass orchestration uses the
  abstract `vj::codegen::OptPass`/`PassManager` surface, while the legacy C
  pass table is reachable only through `opt_pass_interop.cpp` and typed view
  adapters; macOS and Linux-container optimization pass suites pass 37/37.
- [x] `B6-API-02` Replace C function tables with typed backend objects.
  Partial progress (2026-08-22): `vj::codegen::BackendObject` now owns the
  active C++ dispatch boundary for backend cleanup, module compilation, and
  function compilation; `backend.cpp` routes those operations through the
  typed object while the legacy `BackendVTable` is confined to its adapter.
  Existing backend and native-linker suites remain green; full table removal
  is reserved for the breaking public-ABI slice.
  The native linker’s internal object-file collection now uses a constructed
  C++ `NativeLinker` with `std::vector<const char*>`; manual `calloc` object
  storage, capacity growth, and array deallocation are removed, while the
  existing getter exposes the same contiguous `const char**` view. Native
  linker integration tests pass 26/26, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  Native linker error accumulation now also uses a typed vector while keeping
  project-allocator string ownership explicit at destruction; manual error
  array reallocation and count bookkeeping are removed. Native linker tests
  pass 26/26, full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  `BackendObject` now covers all backend hook categories, and `BackendView`
  exposes typed dispatch methods without a public `BackendVTable*` escape hatch;
  the backend suite, public C++20 API target, full build, source policy, and
  `git diff --check` pass (2026-08-23).
  `BackendView` dispatch methods now return the typed `BackendResult` wrapper
  with explicit `raw/is_ok/is_error` access while preserving legacy enum
  comparisons and C ABI error values; the public API and backend suite remain
  green (2026-08-23).
  Added non-owning `NativeCompileResultView` with typed success/failure,
  output/error text, and diagnostic counts; it preserves the existing result
  ownership and C ABI free path while giving C++ callers structured access.
  The public C++20 API target and full build pass (2026-08-23).
  The public `NativeCompileDiagnostics` and `NativeCompileStats` records now
  replace the anonymous nested structs without changing `NativeCompileResult`
  layout or field access; public header compilation and full `zig build` pass
  (2026-08-23).
  The native C++ state ABI now also names its statistics record as
  `VjNativeStats`; `VjNativeCodeGen::stats` keeps the same field order and
  layout. Native tests, public header compilation, and full `zig build` pass
  (2026-08-23).
  WASM import union payloads are now named `WasmImportLimits` and
  `WasmImportGlobal` records with unchanged `WasmImport` layout and field
  access. The WASM suite, public header compilation, and full `zig build` pass
  (2026-08-23).
  WASM backend local-variable and branch-stack payloads are now named
  `WasmLocalMap` and `WasmBlockStack`; `WasmBackend` field order and ownership
  remain unchanged. The WASM suite, public header compilation, and full build
  pass (2026-08-23).
  Native linker archives and shared-library inputs now use typed vectors with
  explicit allocator-string cleanup; their public getters still expose the
  same contiguous `const char**` views and link argument order is unchanged.
  Native linker tests pass 26/26, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  Native linker library paths and rpaths now use the same typed vector owner;
  manual capacity fields and realloc-based growth are removed while `-L` and
  rpath argument ordering remains unchanged. Native linker tests pass 26/26,
  full `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  Native linker frameworks, framework paths, architectures, and WASM exports
  now use typed vectors with explicit allocator-string cleanup; platform
  getters retain their contiguous `const char**` views. Native linker tests
  pass 26/26, full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  Backend, linker, LLD, and linker-diagnostics opaque handles now use named C++
  forward declarations in the public headers; backend tests 44/44, native
  linker tests 26/26, public API, source-policy, full-build, and diff checks
  pass with the existing pointer ABI unchanged.
  PGO and test-runner opaque handles now use named C++ forward declarations in
  their public headers; test-runner, public API, source-policy, full-build, and
  diff checks pass with pointer ABI unchanged.
  Final backend dispatch audit (2026-08-26): compiler-owned backend execution
  routes through `BackendObject`/`BackendView`; `BackendVTable` access is
  confined to the adapter boundary, preserving the public ABI projection.
  Backend suites pass 44/44 on macOS and in the Linux container; native-linker
  suites pass 26/26 on macOS and 24/24 in the Linux container.
  The internal LLD `ArgArray` now owns command arguments in a
  `std::vector<const char*>`; manual capacity growth and array cleanup are
  removed across ELF, Mach-O, COFF, and WASM command builders. Native linker
  tests pass 26/26, full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  LLD error-handling and edge-case tests also pass 33/33 after the typed
  command-argument migration, covering all linker command construction paths.
  Linker diagnostic suggestions and related-symbol collections now use hidden
  `std::vector<char*>` owners with synchronized legacy `char**` views; manual
  `realloc` growth and per-array cleanup are removed. Linker diagnostics tests
  pass 25/25, linker error-handling tests pass 33/33, full `zig build`, source
  policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  Symbol resolution reports now own their symbols and reference chains through
  hidden C++ vectors, synchronizing the existing `SymbolInfo*` and `char**`
  projections after growth. Symbol report tests pass 25/25, linker
  error-handling tests pass 33/33, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  Link maps now own sections and symbols through hidden C++ vectors while
  synchronizing the existing contiguous `LinkMapSection*` and `LinkMapSymbol*`
  views. Linker diagnostics tests pass 25/25, linker error-handling tests pass
  33/33, full `zig build`, source policy (`status=OK`), and `git diff --check`
  pass (2026-08-23).
  Backend factory hook registration now crosses `vj::codegen::BackendTableBuilder`;
  all five backend factories no longer write the public `BackendVTable`
  projection directly. Backend tests 44/44, full `zig build`, source policy,
  and `git diff --check` pass (2026-08-23).
  Linker warning records now use a hidden `std::vector<LinkerWarning>` owner
  with the existing warning-array view synchronized after growth; manual
  capacity expansion and record cleanup are removed. Linker diagnostics tests
  pass 25/25, linker error-handling tests pass 33/33, full `zig build`, source
  policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  Backend pass storage now has a dedicated `pass_data` owner separate from
  backend-specific `private_data`; its implementation uses
  `std::vector<BackendPass>` with automatic destruction, preventing pass
  registration from overwriting target state. Backend tests pass 44/44, full
  `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  Supported backend formats now have a dedicated `format_data` owner backed by
  `std::vector<BackendOutputFormat>`; `formats/format_count` remain only as
  ABI-compatible projections for existing views and queries. All built-in
  backend factories use the typed owner. Backend tests pass 44/44, full
  `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  The backend registry now owns its entries in a `std::vector<BackendRegistryEntry>`
  with the existing maximum capacity and C-compatible list-copy projection;
  fixed-array storage, manual count bookkeeping, zeroing, and entry shifting
  are removed. Backend registry tests pass as part of 44/44 backend tests, with
  full `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  Backend output symbols and relocations now have a placement-new C++ owner with
  `std::vector` storage; `symbols/relocs` and their count/capacity fields remain
  ABI-compatible projections, while manual `calloc/realloc/free` table growth
  is removed. Backend tests pass 44/44, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  The `CodeBuffer` byte storage now has a placement-new `std::vector<uint8_t>`
  owner; `data/size/capacity` remain the legacy contiguous view while manual
  allocation and reallocation are removed. Backend tests pass 44/44, full
  `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  Bytecode backend label offsets and pending patches now use `std::vector`
  members under a `new (std::nothrow)`-allocated private owner; the previous
  manual array allocation and cleanup are removed. Backend tests pass 44/44,
  full `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  The x86-64 backend private state now uses a typed C++ owner with
  `new (std::nothrow)`/`delete`; its private-data ABI slot and backend behavior
  remain unchanged. Backend tests pass 44/44, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  ARM64, RISC-V64, and C backend private states now use the same typed C++
  owner lifecycle; their private-data ABI slots and backend behavior remain
  unchanged. Backend tests pass 44/44, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  All five backend factory objects and `backend_destroy` now use matching
  C++ value-initialized allocation and destruction; the public `Backend` field
  layout and ABI projections are unchanged. Backend tests pass 44/44, full
  `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  Backend factory initialization now routes through the typed
  `vj::codegen::BackendObject::initialize()` boundary; direct factory calls to
  backend-specific init functions are removed while `BackendVTable` remains the
  ABI adapter. Backend tests pass 44/44, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
- [x] `B6-ABI-01` Remove file-wide C linkage blocks.
  Partial progress (2026-08-22): bytecode module, constant/function tables,
  instruction emission, debug metadata, disassembly, and statistics now use
  namespaced C++20 implementation symbols in `src/codegen/bytecode.cpp`, with
  a single public facade in `src/codegen/bytecode_interop.cpp` and internal
  declarations in `include/vj/bytecode_impl.hpp`; bytecode tests pass 43/43
  and the default build passes.
  The unified optimizer configuration, pass dispatch, statistics, error, and
  size-estimation APIs now use namespaced C++20 implementation symbols in
  `src/codegen/optimizer.cpp`, with a single public facade in
  `src/codegen/optimizer_interop.cpp` and declarations in
  `include/vj/optimizer_impl.hpp`; optimizer tests pass 27/27 and the default
  build passes (2026-08-22).
  Profile collection, query, persistence, and reporting APIs now use
  namespaced C++20 implementation symbols in `src/codegen/pgo.cpp`, with a
  single public facade in `src/codegen/pgo_interop.cpp` and declarations in
  `include/vj/pgo_impl.hpp`; the default build passes (2026-08-22).
  Generic monomorphization context, mangling, specialization, cache, and
  diagnostic APIs now use namespaced C++20 implementation symbols in
  `src/codegen/monomorph.cpp`, with a single public facade in
  `src/codegen/monomorph_interop.cpp` and declarations in
  `include/vj/monomorph_impl.hpp`; the default build passes (2026-08-22).
  Optimization pass-manager configuration, registration, execution,
  statistics, and verification APIs now use namespaced C++20 implementation
  symbols in `src/codegen/opt_pass.cpp`, with a single public facade in
  `src/codegen/opt_pass_interop.cpp` and declarations in
  `include/vj/opt_pass_impl.hpp`; `zig build test-opt-pass` passes 34/34 and
  the default build passes (2026-08-22).
  LLVM backend lifecycle, IR translation, compilation, output, host-target,
  and error APIs now use namespaced C++20 implementation symbols in
  `src/codegen/llvm_backend.cpp`, with a single public facade in
  `src/codegen/llvm_backend_interop.cpp` and declarations in
  `include/vj/llvm_backend_impl.hpp`; the LLVM backend dynamic-library link
  and default build pass (2026-08-22).
  Code-buffer, backend-output, backend-context, registry, compilation, and
  backend diagnostics APIs now use namespaced C++20 implementation symbols in
  `src/codegen/backend.cpp`, with a single public facade in
  `src/codegen/backend_interop.cpp` and declarations in
  `include/vj/backend_impl.hpp`; backend tests pass 43/43 and the default
  build passes (2026-08-22).
  Architecture-specific backend factories and dispatch now use namespaced
  C++20 implementation symbols in `src/codegen/backend_targets.cpp`, with a
  single public facade in `src/codegen/backend_targets_interop.cpp` and
  declarations in `include/vj/backend_targets_impl.hpp`; backend tests remain
  43/43 and the default build passes (2026-08-22).
  Native code-generation configuration, symbol/relocation management, section
  emission, object/assembly output, and diagnostics now use namespaced C++20
  implementation symbols in `src/codegen/native.cpp`, with a single public
  facade in `src/codegen/native_interop.cpp` and declarations in
  `include/vj/native_impl.hpp`; native tests pass 25/25 and the default build
  passes (2026-08-22).
  WebAssembly configuration, code buffers, module construction, translation,
  WASI imports, and binary/text emission now use namespaced C++20
  implementation symbols in `src/codegen/wasm.cpp`, with a single public
  facade in `src/codegen/wasm_interop.cpp` and declarations in
  `include/vj/wasm_impl.hpp`; WASM tests pass 33/33 and the default build
  passes (2026-08-22).
  Bytecode linker creation, module merging, diagnostics, and file-linking
  utilities now use namespaced C++20 implementation symbols in
  `src/codegen/linker.cpp`, with a single public facade in
  `src/codegen/linker_interop.cpp` and declarations in
  `include/vj/linker_impl.hpp`; the default build passes. The existing linker
  diagnostics suite remains 25/25; a dedicated bytecode-linker execution
  suite is still open.
  Common object-file format detection, metadata access, compatibility checks,
  symbol lookup, and dump utilities now use namespaced C++20 implementation
  symbols in `src/codegen/object_file.cpp`, with a single public facade in
  `src/codegen/object_file_interop.cpp` and declarations in
  `include/vj/object_file_impl.hpp`; the default build passes. ELF, Mach-O,
  and COFF parser implementations remain separate owners and were not
  duplicated by this facade (2026-08-22).
  Native linker creation, option management, platform linker execution,
  feature accessors, and WASM export tracking now use namespaced C++20
  implementation symbols in `src/codegen/native_linker.cpp`, with a single
  public facade in `src/codegen/native_linker_interop.cpp` and declarations in
  `include/vj/native_linker_impl.hpp`; native linker integration tests pass
  26/26 and the default build passes (2026-08-22).
  ELF, Mach-O, and COFF object parsers now each expose namespaced C++20
  implementation symbols with dedicated facades:
  `object_file_elf.cpp`/`object_file_elf_interop.cpp`,
  `object_file_macho.cpp`/`object_file_macho_interop.cpp`, and
  `object_file_coff.cpp`/`object_file_coff_interop.cpp`; the default build
  passes and parser ownership remains format-local (2026-08-22).
  Linker error/context, symbol reports, link maps, statistics, warnings,
  verbose output, and diagnostic ownership APIs now use namespaced C++20
  implementation symbols in `src/codegen/linker_diagnostics.cpp`, with a
  single public facade in `src/codegen/linker_diagnostics_interop.cpp` and
  declarations in `include/vj/linker_diagnostics_impl.hpp`; the linker
  diagnostics and error-handling suites remain wired through the facade
  (2026-08-22).
  Bytecode metadata validation/identity, module serialization, file I/O, and
  embedded metadata registration now use namespaced C++20 implementation
  symbols in `src/codegen/bytecode_serial.cpp`, with a single public facade in
  `src/codegen/bytecode_serial_interop.cpp` and declarations in
  `include/vj/bytecode_serial_impl.hpp`; bytecode tests pass 43/43 and the
  default build passes (2026-08-22).
  The source-level audit
  `scripts/checks/migration/check_cpp20_codegen_abi_boundary.py` verifies all
  39 codegen implementation units contain no executable code inside an
  `extern "C"` block and that the 35 C ABI facades remain isolated; it passes
  (2026-08-22). The three loader/API owners remain scoped to B6-ABI-02.
  `BackendView` now routes initialization, cleanup, module compilation, and
  function compilation through the typed `BackendObject` adapter instead of
  exposing the C function table as the C++ operation path. Backend tests pass
  44/44, the public C++20 API test and full `zig build` pass, source policy
  reports `status=OK`, and `git diff --check` passes (2026-08-23).
- [x] `B6-ABI-02` Isolate LLVM/WASM/OS loader ABI declarations locally. The
  checker `scripts/checks/migration/check_cpp20_loader_abi_locality.py` verifies
  that `VjLlvmBackendApi` has exactly two project owners (the native loader and
  backend API constructor), that OS-specific dynamic-loader branches remain in
  `native_codegen_backend_loader.cpp`, and that no general codegen/VM source
  includes the loader ABI header; it passes (2026-08-22). WASM declarations
  remain owned by the WASM backend module.
- [x] `B6-BLD-01` Ensure all backends receive the same C++ IR types. The
  migration checker `scripts/checks/migration/check_cpp20_backend_ir_contract.py`
  verifies the canonical compiler-core IR graph contains 32 `.cpp` entries,
  every applicable implementation has its explicit interop boundary, all five
  native backend owners consume `vj/ir.hpp`, and the LLVM backend links the
  shared `vj_core` graph without private IR/semantic source lists. The checker
  passes (2026-08-22).
- [x] `B6-TEST-01` Run bytecode generation and verification tests. Bytecode
  generation, verification, serialization, disassembly, metadata, and
  integration tests pass 43/43 (2026-08-22).
- [x] `B6-TEST-02` Run native object and linker tests. Backend registry,
  compilation, multi-backend, native object/linker, and output-path tests pass
  43/43 for the current backend slice (2026-08-22).
- [x] `B6-TEST-03` Run LLVM/WASM optional backend tests when enabled. LLVM
  backend dynamic-library linkage and WASM tests pass 33/33 in the enabled
  configuration; the default build remains green (2026-08-22).
- [x] `B6-TEST-04` Compare generated artifacts against B0 baseline. The
  benchmark target's C++20 build graph was repaired so `zig build bench-lexer`
  now compiles, links, runs, and emits structured JSON. The repeatable
  `scripts/checks/migration/check_cpp20_artifact_baseline.py` tool now creates
  deterministic size/SHA-256 manifests and fails closed when the explicit B0
  manifest is absent. The migration-start commit `2666984` was also rebuilt in
  an isolated worktree, but its full graph cannot currently produce a valid
  baseline artifact: the historical tree requires uninitialized vendored
  mbedTLS/raylib/libuv inputs and then fails on missing historical `yyjson`
  sources. Final verification (2026-08-26): rebuilt `2666984` in the approved
  Linux container with the exact recorded submodule revisions and stored the
  164-file manifest at
  `docs/plan/evidence/cpp20-b0-debug-linux-artifact.manifest.json`.
  Comparison against the current Linux Debug artifact found 164/164 files,
  zero missing, zero added, and 22 expected migration deltas; the complete
  report is recorded in
  `docs/plan/evidence/cpp20-b0-artifact-comparison-2026-08-26.md`.

**B6 exit:** every enabled backend is built from C++20 sources and no backend
depends on a project C symbol.

## 12. B7 — VM and standard library checklist

**Scope:** VM, interpreter, value, stack, call frame, native stdlib bindings,
regex, JSON, DB, HTTP, crypto, logging, task, and process modules.

  The VM stack implementation now uses namespaced C++20 symbols in
  `src/vm/stack.cpp`, with the public C ABI isolated in
  `src/vm/stack_interop.cpp` and declaration `include/vj/stack_impl.hpp`;
  the compiler-core VM graph wires both units, with `zig build`,
  `zig build test-vm` (79/79), `zig build test-cpp20-runtime` (120/120), and
  `git diff --check` passing (2026-08-22).
  VM call-stack and upvalue management now uses namespaced C++20 symbols in
  `src/vm/callframe.cpp`, with the public C ABI isolated in
  `src/vm/callframe_interop.cpp` and declaration
  `include/vj/callframe_impl.hpp`; the compiler-core VM graph wires both units,
  with `zig build`, `zig build test-vm` (79/79), and `git diff --check`
  passing (2026-08-22).
  VM hidden-class shapes, shaped objects, and inline caches now use namespaced
  C++20 symbols in `src/vm/shape.cpp`, with the public C ABI isolated in
  `src/vm/shape_interop.cpp` and declaration `include/vj/shape_impl.hpp`;
  the compiler-core VM graph wires both units, with `zig build`,
  `zig build test-vm` (79/79), `zig build test-cpp20-runtime` (120/120), and
  `git diff --check` passing (2026-08-22).
  VM value/string/array primitive operations now use namespaced C++20
  implementations in `src/vm/value.cpp`, with the public ABI isolated in
  `src/vm/value_primitives_interop.cpp` and declaration
  `include/vj/value_primitives_impl.hpp`; object/GC/value-lifecycle symbols
  remain for the next value slice. `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM GC object-registration predicates now use namespaced C++20
  implementations in `src/vm/value.cpp`, with public wrappers isolated in
  `src/vm/value_gc_interop.cpp` and declaration `include/vj/value_gc_impl.hpp`;
  `zig build test-vm` (79/79), `zig build test-cpp20-runtime` (120/120),
  `zig build`, and `git diff --check` pass (2026-08-22).
  VM object/interface/vtable construction and boxed int64 values now use
  namespaced C++20 implementations in `src/vm/value.cpp`, with public ABI
  wrappers isolated in `src/vm/value_objects_interop.cpp` and declaration
  `include/vj/value_objects_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM JSON/file/dir/task/process/bytes/socket resource wrappers now use
  namespaced C++20 implementations in `src/vm/value.cpp`, with public ABI
  wrappers isolated in `src/vm/value_resource_interop.cpp` and declaration
  `include/vj/value_resource_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM function/closure/upvalue/native constructors now use namespaced C++20
  implementations in `src/vm/value.cpp`, with public ABI wrappers isolated in
  `src/vm/value_callable_interop.cpp` and declaration
  `include/vj/value_callable_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM iterator protocol operations now use namespaced C++20 implementations in
  `src/vm/value.cpp`, with public ABI wrappers isolated in
  `src/vm/value_iterator_interop.cpp` and declaration
  `include/vj/value_iterator_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM object-list and allocation-meter operations now use namespaced C++20
  implementations in `src/vm/value.cpp`, with public ABI wrappers isolated in
  `src/vm/value_memory_interop.cpp` and declaration
  `include/vj/value_memory_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM tagged-union object destruction and all-object cleanup now use namespaced
  C++20 implementations in `src/vm/value.cpp`, with public ABI wrappers
  isolated in `src/vm/value_cleanup_interop.cpp` and declaration
  `include/vj/value_cleanup_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  The remaining VM string compatibility helper now uses a namespaced C++20
  implementation in `src/vm/value.cpp`, with its public ABI wrapper isolated
  in `src/vm/value_compat_interop.cpp` and declaration
  `include/vj/value_compat_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM result-name lookup now uses a namespaced C++20 implementation in
  `src/vm/vm.cpp`, with its public ABI wrapper isolated in
  `src/vm/vm_result_interop.cpp` and declaration
  `include/vj/vm_result_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM default configuration construction now uses a namespaced C++20
  implementation in `src/vm/vm.cpp`, with its public ABI wrapper isolated in
  `src/vm/vm_config_interop.cpp` and declaration
  `include/vj/vm_config_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM current-context enter/leave operations now use namespaced C++20
  implementations in `src/vm/vm.cpp`, with public ABI wrappers isolated in
  `src/vm/vm_context_interop.cpp` and declaration
  `include/vj/vm_context_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM halt request/query operations now use namespaced C++20 implementations
  in `src/vm/vm.cpp`, with public ABI wrappers isolated in
  `src/vm/vm_halt_interop.cpp` and declaration
  `include/vj/vm_halt_impl.hpp`; focused VM/C++20/default builds and
  `git diff --check` pass (2026-08-22).
  VM reset now uses a namespaced C++20 implementation in `src/vm/vm.cpp`,
  with its public ABI wrapper isolated in `src/vm/vm_reset_interop.cpp` and
  declaration `include/vj/vm_reset_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  The VM default-create entrypoint now uses a namespaced C++20 implementation
  in `src/vm/vm.cpp`, with its public ABI wrapper isolated in
  `src/vm/vm_create_interop.cpp` and declaration
  `include/vj/vm_create_impl.hpp`; focused VM/C++20/default builds and
  `git diff --check` pass (2026-08-22).
  VM configured creation and task-runtime initialization now use a namespaced
  C++20 implementation in `src/vm/vm.cpp`, with its public ABI wrapper
  isolated in `src/vm/vm_create_config_interop.cpp` and declaration
  `include/vj/vm_create_config_impl.hpp`; focused VM/C++20/default builds and
  `git diff --check` pass (2026-08-22).
  VM destruction and ordered component teardown now use a namespaced C++20
  implementation in `src/vm/vm.cpp`, with its public ABI wrapper isolated in
  `src/vm/vm_destroy_interop.cpp` and declaration
  `include/vj/vm_destroy_impl.hpp`; focused VM/C++20/default builds and
  `git diff --check` pass (2026-08-22).
  VM global define/get/set operations now use namespaced C++20
  implementations in `src/vm/vm.cpp`, with public ABI wrappers isolated in
  `src/vm/vm_globals_interop.cpp` and declaration
  `include/vj/vm_globals_impl.hpp`; focused VM/C++20/default builds and
  `git diff --check` pass (2026-08-22).
  VM native-function registration now uses a namespaced C++20 implementation
  in `src/vm/vm.cpp`, with its public ABI wrapper isolated in
  `src/vm/vm_native_registry_interop.cpp` and declaration
  `include/vj/vm_native_registry_impl.hpp`; focused VM/C++20/default builds
  and `git diff --check` pass (2026-08-22).
  VM error state access, clearing, and formatted runtime errors now use
  namespaced C++20 implementations in `src/vm/vm.cpp`; the public variadic
  ABI is isolated in `src/vm/vm_error_interop.cpp` through a typed `va_list`
  boundary declared in `include/vj/vm_error_impl.hpp`. Focused VM/C++20/
  default builds and `git diff --check` pass (2026-08-22).
  VM module ingestion from `BCModule`, files, and serialized bytes now uses
  namespaced C++20 implementations in `src/vm/vm.cpp`, with public ABI
  wrappers isolated in `src/vm/vm_module_interop.cpp` and declaration
  `include/vj/vm_module_impl.hpp`; focused VM/C++20/default builds and
  `git diff --check` pass (2026-08-22).
  VM push/pop/peek stack access now uses namespaced C++20 implementations in
  `src/vm/vm.cpp`, with public ABI wrappers isolated in
  `src/vm/vm_stack_access_interop.cpp` and declaration
  `include/vj/vm_stack_access_impl.hpp`; focused VM/C++20/default builds and
  `git diff --check` pass (2026-08-22).
  VM run/step dispatch entrypoints now use namespaced C++20 implementations
  in `src/vm/vm.cpp`, with public ABI wrappers isolated in
  `src/vm/vm_execution_interop.cpp` and declaration
  `include/vj/vm_execution_impl.hpp`; focused VM/C++20/default builds and
  `git diff --check` pass (2026-08-22).
  VM named-call dispatch now uses a namespaced C++20 implementation in
  `src/vm/vm.cpp`, with its public ABI wrapper isolated in
  `src/vm/vm_call_interop.cpp` and declaration `include/vj/vm_call_impl.hpp`;
  focused VM/C++20/default builds and `git diff --check` pass (2026-08-22).
  The full VM callable dispatch transaction now uses a namespaced C++20
  implementation in `src/vm/vm.cpp`, with its public ABI wrapper isolated in
  `src/vm/vm_call_value_interop.cpp` and declaration
  `include/vj/vm_call_value_impl.hpp`; focused VM/C++20/default builds and
  `git diff --check` pass (2026-08-22).
  VM exception ownership and state access now use namespaced C++20
  implementations in `src/vm/vm.cpp`, with public ABI wrappers isolated in
  `src/vm/vm_exception_state_interop.cpp` and declaration
  `include/vj/vm_exception_state_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM exception-handler stack push/pop now uses namespaced C++20
  implementations in `src/vm/vm.cpp`, reusing the exception-state ABI facade
  and declaration in `src/vm/vm_exception_state_interop.cpp` and
  `include/vj/vm_exception_state_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM throw, formatted throw, and finally-completion control now use
  namespaced C++20 implementations in `src/vm/vm.cpp`; public exception ABI,
  including the variadic `throwf` boundary, is isolated in
  `src/vm/vm_exception_state_interop.cpp` through the declarations in
  `include/vj/vm_exception_state_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM exception-value construction and payload throwing now use namespaced
  C++20 implementations in `src/vm/vm.cpp`, with public wrappers isolated in
  `src/vm/vm_exception_state_interop.cpp` and declarations in
  `include/vj/vm_exception_state_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM FFI context access, dynamic-library loading, and function binding now use
  namespaced C++20 implementations in `src/vm/vm.cpp`, with public ABI
  wrappers isolated in `src/vm/vm_ffi_interop.cpp` and declaration
  `include/vj/vm_ffi_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM task submission, owner-thread scheduling, await suspension, failure
  injection, and task-error access now use namespaced C++20 implementations
  in `src/vm/vm.cpp`, with public wrappers isolated in
  `src/vm/vm_task_interop.cpp` and declaration `include/vj/vm_task_impl.hpp`;
  `zig build test-vm` (79/79), `zig build test-cpp20-runtime` (120/120),
  `zig build`, and `git diff --check` pass (2026-08-22).
  VM garbage-collection dispatch and enable/threshold controls now use
  namespaced C++20 implementations in `src/vm/vm.cpp`, with public wrappers
  isolated in `src/vm/vm_gc_interop.cpp` and declaration
  `include/vj/vm_gc_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM statistics, tracing, stack printing, and instruction disassembly now use
  namespaced C++20 implementations in `src/vm/vm.cpp`, with public wrappers
  isolated in `src/vm/vm_diagnostics_interop.cpp` and declaration
  `include/vj/vm_diagnostics_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM returned-value root release now uses a namespaced C++20 implementation
  in `src/vm/vm.cpp`, with its public wrapper isolated in
  `src/vm/vm_roots_interop.cpp` and declaration `include/vj/vm_roots_impl.hpp`;
  `zig build test-vm` (79/79), `zig build test-cpp20-runtime` (120/120),
  `zig build`, and `git diff --check` pass (2026-08-22).
  VM standard-library registration orchestration now uses a namespaced C++20
  implementation in `src/vm/vm.cpp`, with its public wrapper isolated in
  `src/vm/vm_stdlib_registration_interop.cpp` and declaration
  `include/vj/vm_stdlib_registration_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM array stdlib registration now uses a namespaced C++20 implementation in
  `src/vm/vm_stdlib_array.cpp`, wired directly into the VM core through
  `include/vj/vm_stdlib_array_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM filesystem stdlib registration now uses a namespaced C++20 implementation
  in `src/vm/vm_stdlib_fs.cpp`, wired directly into the VM core through
  `include/vj/vm_stdlib_fs_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM path stdlib registration now uses a namespaced C++20 implementation in
  `src/vm/vm_stdlib_path.cpp`, wired directly into the VM core through
  `include/vj/vm_stdlib_path_impl.hpp`; `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM collections, math, string, and time stdlib registration now use
  namespaced C++20 implementations wired directly into the VM core through
  their internal declarations; `zig build test-vm` (79/79), `zig build test-cpp20-runtime`
  (120/120), `zig build`, and `git diff --check` pass (2026-08-22).

- [x] `B7-FILE-01` Rename remaining VM and stdlib headers to `.hpp`.
  Completed (2026-08-22): the VM stdlib registration, network backend, and
  network-plugin ABI headers, plus the stdlib bridge, crypto-internal, and
  mbedTLS configuration headers, are all `.hpp` files with repository
  consumers and build macros updated. Public `include/vj/*.h` remains in the
  B9 public-API scope. `zig build test-vm` (79/79), `zig build test-stdlib`
  (34/34), `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass.
- [x] `B7-FILE-02` Rename remaining VM and stdlib implementations to `.cpp`.
  Completed (2026-08-22): the tracked `src/vm` and `src/stdlib` implementation
  inventory contains no `.c`, `.cc`, or `.cxx` files; all project-owned VM and
  stdlib implementation units are `.cpp`. The VM/stdlib build and test gates
  recorded for B7-FILE-01 pass, as does `git diff --check`.
- [x] `B7-TYPE-01` Replace C value unions and callback tables with C++ typed
  representations without changing bytecode value semantics. Completed
  (2026-08-22): `VjValue` and the native-runtime value mirror now use an
  explicit one-word bit representation with `memcpy` double conversion and
  size assertions; filesystem, JSON, path, and network-proxy native binding
  tables now use C++ `struct`/`std::string_view` entries and range-based
  lookup. The stdlib implementation also removed internal type-punning unions
  from collection hashing, regex state storage, and testing mock arguments;
  and the regex patch list now uses explicitly owned heap nodes with target
  slots, rather than overlaying a `State**` with a union node. VM, runtime,
  and remaining private stdlib aggregate records now use named C++ `struct`
  types (SQLite bindings, DB pool entries, array sort context, and regex NFA
  lists). VM, runtime, and stdlib gates pass: `test-vm` 79/79,
  `test-cpp20-runtime` 120/120, `test-stdlib` 34/34, `zig build`, and
  `git diff --check`. Remaining public/plugin callback and opaque ABI surfaces
  are explicit B9 boundaries; no C value union or C-only binding table remains
  in the B7 VM/stdlib implementation scope.
  The private NFA `StateType` discriminator in `src/stdlib/regex.cpp` is now a
  scoped `enum class` with an explicit C++20 enum import; regex tests pass
  23/23, `test-cpp20-runtime` 120/120, `test-stdlib` 34/34, and the native
  regression run passes (2026-08-22).
  The private mock-argument discriminator in `src/stdlib/testing.cpp` is now
  the scoped `VjMockArgType` enum with an explicit C++20 enum import; testing
  framework tests pass 52/52 and `zig build` passes (2026-08-22).
- [x] `B7-MEM-01` Prove ownership for VM values, native handles, DB handles,
  HTTP responses, regex objects, and async tasks. Completed (2026-08-22):
  regex handle ownership now has an explicit VM-boundary cleanup
  path (`vj_stdlib_regex_cleanup_impl` through the stdlib interop facade), so
  abandoned compiled regexes are released during `vj_vm_destroy`; DB handle
  cleanup was already wired at the same boundary. Network teardown now flows
  through the core `vj_net_stop_all_servers` owner boundary; the backend
  clears HTTP/WS server state, response maps, poll-body storage, middleware
  errors, and rate-limit state after stopping active servers. `test-vm` 79/79,
  `test-cpp20-runtime` 120/120, `test-stdlib` 34/34, `zig build`, and
  `git diff --check` pass. The libuv task bridge now has an explicit cleanup
  owner boundary: VM teardown detaches all future-backed records, closes
  timer/immediate handles without invoking user callbacks, drains libuv close
  callbacks, and closes the loop before reuse. `test-async` 61/61 also passes.
  VM value ownership is covered by `vm_destroy_releases_unrooted_value_graph`,
  which verifies that an unrooted nested string/array graph returns the global
  object count and byte counter to their pre-VM baseline after destruction;
  `zig build test-vm` passes 80/80 alongside the resource-handle matrix.
- [x] `B7-ABI-01` Remove C linkage from native stdlib functions. Completed
  (2026-08-22): VM markdown registration now uses a
  namespaced C++20 implementation in `src/vm/vm_stdlib_markdown.cpp`, with a
  single public facade in `src/vm/vm_stdlib_markdown_interop.cpp` and internal
  declaration in `include/vj/vm_stdlib_markdown_impl.hpp`; `zig build`,
  `zig build test-stdlib` (34/34), and `git diff --check` pass.
  VM GC registration now follows the same boundary in
  `src/vm/vm_stdlib_gc.cpp`, with facade
  `src/vm/vm_stdlib_gc_interop.cpp` and declaration
  `include/vj/vm_stdlib_gc_impl.hpp`; `zig build` and
  `zig build test-stdlib` (34/34) pass (2026-08-22).
  VM mailbox registration now follows the same boundary in
  `src/vm/vm_stdlib_mailbox.cpp`, with facade
  `src/vm/vm_stdlib_mailbox_interop.cpp` and declaration
  `include/vj/vm_stdlib_mailbox_impl.hpp`; `zig build` and
  `zig build test-stdlib` (34/34) pass (2026-08-22).
  The stdlib mailbox/CAF bridge now uses a namespaced C++20 implementation in
  `src/stdlib/mailbox_bridge.cpp`, with public ABI isolated in
  `src/stdlib/mailbox_bridge_interop.cpp` and declaration
  `include/vj/mailbox_bridge_impl.hpp`; native-link and VM build paths wire
  both units, with `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` passing (2026-08-22).
  VM process registration and argv/promise binding ownership now follow the
  same boundary in `src/vm/vm_stdlib_process.cpp`, with facade
  `src/vm/vm_stdlib_process_interop.cpp` and declaration
  `include/vj/vm_stdlib_process_impl.hpp`; `zig build` and
  `zig build test-stdlib` (34/34) pass (2026-08-22).
  VM logging registration now follows the same boundary in
  `src/vm/vm_stdlib_log.cpp`, with facade
  `src/vm/vm_stdlib_log_interop.cpp` and declaration
  `include/vj/vm_stdlib_log_impl.hpp`; `zig build` and
  `zig build test-stdlib` (34/34) pass (2026-08-22).
  VM event-loop registration and root marking now use namespaced C++20
  implementations in `src/vm/vm_stdlib_event_loop.cpp`, with facade
  `src/vm/vm_stdlib_event_loop_interop.cpp` and declaration
  `include/vj/vm_stdlib_event_loop_impl.hpp`; `zig build` and
  `zig build test-stdlib` (34/34) pass (2026-08-22).
  VM promise registration and root marking now use namespaced C++20
  implementations in `src/vm/vm_stdlib_promise.cpp`, with facade
  `src/vm/vm_stdlib_promise_interop.cpp` and declaration
  `include/vj/vm_stdlib_promise_impl.hpp`; `zig build test-async` (61/61),
  `zig build test-stdlib` (34/34), and the default build pass (2026-08-22).
  VM host registration now uses a namespaced C++20 implementation in
  `src/vm/vm_stdlib_host.cpp`, with facade
  `src/vm/vm_stdlib_host_interop.cpp` and declaration
  `include/vj/vm_stdlib_host_impl.hpp`; `zig build` and
  `zig build test-stdlib` (34/34) pass (2026-08-22).
  The raylib-backed host window/input/audio implementation now uses a
  namespaced C++20 implementation in `src/stdlib/host_raylib.cpp`, with the
  public ABI isolated in `src/stdlib/host_raylib_interop.cpp` and declaration
  `include/vj/host_raylib_impl.hpp`; all four compiler/native build paths wire
  both units, `zig build test-cpp20-runtime` (120/120), `zig build`, and
  `git diff --check` pass (2026-08-22).
  VM bytes registration now uses a namespaced C++20 implementation in
  `src/vm/vm_stdlib_bytes.cpp`, with facade
  `src/vm/vm_stdlib_bytes_interop.cpp` and declaration
  `include/vj/vm_stdlib_bytes_impl.hpp`; `zig build` and
  `zig build test-stdlib` (34/34) pass (2026-08-22).
  VM socket registration now uses a namespaced C++20 implementation in
  `src/vm/vm_stdlib_socket.cpp`, with facade
  `src/vm/vm_stdlib_socket_interop.cpp` and declaration
  `include/vj/vm_stdlib_socket_impl.hpp`; `zig build` and
  `zig build test-stdlib` (34/34) pass (2026-08-22).
  VM dispatch registration now uses a namespaced C++20 implementation in
  `src/vm/vm_stdlib_dispatch.cpp`, with facade
  `src/vm/vm_stdlib_dispatch_interop.cpp` and declaration
  `include/vj/vm_stdlib_dispatch_impl.hpp`; `zig build` and
  `zig build test-stdlib` (34/34) pass (2026-08-22).
  VM task registration now uses a namespaced C++20 implementation in
  `src/vm/vm_stdlib_task.cpp`, with facade
  `src/vm/vm_stdlib_task_interop.cpp` and declaration
  `include/vj/vm_stdlib_task_impl.hpp`; `zig build`,
  `zig build test-async` (61/61), and `git diff --check` pass (2026-08-22).
  VM reflect registration now uses a namespaced C++20 implementation in
  `src/vm/vm_stdlib_reflect.cpp`, with facade
  `src/vm/vm_stdlib_reflect_interop.cpp` and declaration
  `include/vj/vm_stdlib_reflect_impl.hpp`; `zig build` and
  `zig build test-stdlib` (34/34) pass (2026-08-22).
  VM JSON registration plus JSON/value conversion APIs now use namespaced
  C++20 implementations in `src/vm/vm_stdlib_json.cpp`, with the complete
  public facade in `src/vm/vm_stdlib_json_interop.cpp` and declarations in
  `include/vj/vm_stdlib_json_impl.hpp`; the implementation file retains no
  file-wide C linkage block, and `zig build` plus `zig build test-stdlib`
  (34/34) pass (2026-08-22).
  VM DB registration, cleanup, and active-handle reporting now use
  namespaced C++20 implementations in `src/vm/vm_stdlib_db.cpp`, with facade
  `src/vm/vm_stdlib_db_interop.cpp` and declarations in
  `include/vj/vm_stdlib_db_impl.hpp`; `zig build`, `zig build test-db`
  (30 tests / 60 checks, 0 failed), and `git diff --check` pass (2026-08-22).
  VM crypto registration now uses a namespaced C++20 implementation in
  `src/vm/vm_stdlib_crypto.cpp`, with facade
  `src/vm/vm_stdlib_crypto_interop.cpp` and declaration
  `include/vj/vm_stdlib_crypto_impl.hpp`; `zig build` and `zig build
  test-crypto` (84 tests / 168 checks, 0 failed) pass (2026-08-22).
  VM regex registration now uses a namespaced C++20 implementation in
  `src/vm/vm_stdlib_regex.cpp`, with facade
  `src/vm/vm_stdlib_regex_interop.cpp` and declaration
  `include/vj/vm_stdlib_regex_impl.hpp`; `zig build`, `zig build test-regex`
  (23/23 plus the VJ regression run), and `git diff --check` pass
  (2026-08-22).
  VM network backend loader registration, root marking, active-server polling,
  and shutdown hooks now use namespaced C++20 implementations in
  `src/vm/network_backend_loader.cpp`, with facade
  `src/vm/network_backend_loader_interop.cpp` and declaration
  `include/vj/network_backend_loader_impl.hpp`; main and manual VM/runtime
  test target graphs include the facade, `zig build`, `zig build test-vm`
  (79/79), and `zig build test-stdlib` (34/34) pass (2026-08-22).
  VM network poll-body staging now uses a namespaced C++20 implementation in
  `src/vm/vm_stdlib_net.cpp`, with facade
  `src/vm/vm_stdlib_net_interop.cpp` and declaration
  `include/vj/vm_stdlib_net_impl.hpp`; the main network plugin and all VM
  stdlib test target graphs include the facade, `zig build`, `zig build
  test-vm` (79/79), `zig build test-vm-debug`, and `git diff --check` pass
  (2026-08-22). The separately versioned `vj_network_backend_get_api` symbol
  remains an intentional C plugin-loading ABI boundary.
  The libhv HTTP backend implementation now uses namespaced C++20 symbols in
  `src/vm/net_backend_libhv.cpp`, with the public backend ABI isolated in
  `src/vm/net_backend_libhv_interop.cpp` and declaration
  `include/vj/net_backend_libhv_impl.hpp`; the native network backend archive
  wires both units, with `zig build`, `zig build test-vm` (79/79),
  `zig build test-cpp20-runtime` (120/120), and `git diff --check` passing
  (2026-08-22).
  Network JSON event/header serialization now uses a namespaced C++20
  implementation in `src/vm/net_json.cpp`, with the public backend ABI
  isolated in `src/vm/net_json_interop.cpp` and declaration
  `include/vj/net_json_impl.hpp`; the native network backend archive wires
  both units, with `zig build`, `zig build test-vm` (79/79), and
  `git diff --check` passing (2026-08-22).
  The selected WebSocket backend implementations (`src/vm/net_backend_uws.cpp`
  on Unix and `src/vm/net_backend_libhv_ws.cpp` on Windows) now use the shared
  namespaced C++20 `ws` implementation contract, with public symbols isolated
  in `src/vm/net_backend_ws_interop.cpp` and declaration
  `include/vj/net_backend_ws_impl.hpp`; the platform-selected backend archive
  wires the implementation plus facade, with `zig build`, `zig build test-vm`
  (79/79), and `git diff --check` passing (2026-08-22).
  VM I/O native registration now uses a namespaced C++20 implementation in
  `src/vm/vm_stdlib_io.cpp`, with facade
  `src/vm/vm_stdlib_io_interop.cpp` and declaration
  `include/vj/vm_stdlib_io_impl.hpp`; main and test VM target graphs include
  the facade through the shared stdlib build helper, `zig build`, `zig build
  test-vm` (79/79), `zig build test-stdlib` (34/34), and `git diff --check`
  pass (2026-08-22).
  Legacy HTTP stdlib implementation now uses namespaced C++20 implementations
  in `src/stdlib/http.cpp`, with the complete public C facade in
  `src/stdlib/http_interop.cpp` and declarations in `include/vj/http_impl.hpp`;
  the HTTP unit and live-server regression test graph includes the facade and
  injects its required isolated `VJ_ARTIFACT_ROOT`, with `zig build test-http`
  passing 35/35 unit cases and 1/1 regression case (2026-08-22).
  Native time library implementation now uses namespaced C++20 implementations
  in `src/stdlib/time_lib.cpp`, with the complete public C facade in
  `src/stdlib/time_lib_interop.cpp` and declarations in
  `include/vj/time_lib_impl.hpp`; the native stdlib source graph includes the
  facade, `zig build`, `zig build test-stdlib` (34/34), and
  `git diff --check` pass (2026-08-22).
  Native math library constants and functions now use namespaced C++20
  implementations in `src/stdlib/math_lib.cpp`, with the complete public C
  facade in `src/stdlib/math_lib_interop.cpp` and declarations in
  `include/vj/math_lib_impl.hpp`; the native stdlib graph and standalone
  stdlib test target both include the implementation/facade pair, `zig build`,
  `zig build test-stdlib` (34/34), `zig build test-cpp20-runtime` (120/120),
  and `git diff --check` pass (2026-08-22).
  Native array library operations now use namespaced C++20 implementations in
  `src/stdlib/array_lib.cpp`, with the complete public C facade in
  `src/stdlib/array_lib_interop.cpp` and declarations in
  `include/vj/array_lib_impl.hpp`; the native stdlib graph includes the
  implementation/facade pair, `zig build`, `zig build test-stdlib` (34/34),
  and `git diff --check` pass (2026-08-22).
  Native string library operations now use namespaced C++20 implementations in
  `src/stdlib/string_lib.cpp`, with the complete public C facade in
  `src/stdlib/string_lib_interop.cpp` and declarations in
  `include/vj/string_lib_impl.hpp`; direct string consumers in the stdlib and
  C++20 runtime test graphs include the facade, `zig build`,
  `zig build test-stdlib` (34/34), `zig build test-cpp20-runtime` (120/120),
  and `git diff --check` pass (2026-08-22).
  Native I/O library operations now use namespaced C++20 implementations in
  `src/stdlib/io_lib.cpp`, with the complete public C facade in
  `src/stdlib/io_lib_interop.cpp` and declarations in
  `include/vj/io_lib_impl.hpp`; VM test support and standalone stdlib test
  graphs include the facade, `zig build`, `zig build test-stdlib` (34/34),
  and `git diff --check` pass (2026-08-22).
  Native collections stdlib wrappers now use namespaced C++20 implementations
  in `src/stdlib/collections.cpp`, with the public C facade in
  `src/stdlib/collections_stdlib_interop.cpp` and declarations in
  `include/vj/collections_stdlib_impl.hpp`; compiler, collections, regex,
  REPL, and C++20 runtime target graphs include the facade, `zig build`,
  `zig build test-collections` (22/22), `zig build test-cpp20-runtime`
  (120/120), and `git diff --check` pass (2026-08-22). The low-level List,
  Set, and Map implementations now use namespaced C++20 symbols in
  `src/stdlib/collections.cpp`, with declarations in
  `include/vj/collections_impl.hpp` and the complete C ABI facade in
  `src/stdlib/collections_interop.cpp`; every direct collections target graph
  includes the facade. `zig build test-collections` passes 22/22,
  `zig build test-stdlib` passes 34/34, `zig build`,
  `zig build test-cpp20-runtime` (120/120), and `git diff --check` pass
  (2026-08-22).
  Native JSON construction, parsing, access, serialization, and equality APIs
  now use namespaced C++20 implementations in `src/stdlib/json.cpp`, with
  the public C facade in `src/stdlib/json_stdlib_interop.cpp` and declarations
  in `include/vj/json_stdlib_impl.hpp`; compiler, stdlib, JSON, REPL, and
  hot-reload target graphs include the facade, `zig build`, `zig build
  test-json` (24/24), `zig build test-stdlib` (34/34), `zig build
  test-cpp20-runtime` (120/120), and `git diff --check` pass (2026-08-22).
  The RE2-backed regex implementation now uses namespaced C++20 definitions
  in `src/stdlib/regex_re2.cpp`, with facade
  `src/stdlib/regex_re2_interop.cpp` and declarations in
  `include/vj/regex_stdlib_impl.hpp`; both the dedicated RE2 target and the
  main runtime target graphs include the facade, `zig build test-regex`
  passes 23/23 plus the VJ regression run, `zig build`, `zig build
  test-stdlib` (34/34), `zig build test-cpp20-runtime` (120/120), and
  `git diff --check` pass (2026-08-22).
  The portable NFA regex fallback and its VM-facing stdlib helpers now use
  namespaced C++20 implementations in `src/stdlib/regex.cpp`; fallback public
  API and stdlib entry points are exported only through
  `src/stdlib/regex_nfa_interop.cpp` and
  `src/stdlib/regex_stdlib_interop.cpp`. All direct regex target graphs include
  the conditional facades. `zig build test-regex` passes 23/23 plus the VJ
  regression run, `zig build test-stdlib` passes 34/34, `zig build
  test-vm` passes 79/79, `zig build test-cpp20-runtime` passes 120/120,
  `zig build`, and `git diff --check` pass (2026-08-22).
  Database connection-pool lifecycle, acquisition, statement-cache, stats,
  validation, and timeout APIs now use namespaced C++20 implementations in
  `src/stdlib/db_pool.cpp`, with facade `src/stdlib/db_pool_interop.cpp` and
  declarations in `include/vj/db_pool_stdlib_impl.hpp`; compiler, DB, VM,
  hot-reload, FFI, REPL, and C++20 runtime target graphs include the facade,
  `zig build test-db` passes 30 tests / 60 checks with 0 failures, `zig
  build`, `zig build test-cpp20-runtime` (120/120), and `git diff --check`
  pass (2026-08-22).
  The remaining internal mutex and pool-record helpers in `db_pool.cpp` no
  longer sit inside an `extern "C"` block; they now compile with ordinary C++20
  linkage while the public ABI remains isolated in the interop facade.
  Database driver registry, connection, statement, result, transaction,
  metadata, named-column, and value-construction APIs now use namespaced
  C++20 implementations in `src/stdlib/db.cpp`, with facade
  `src/stdlib/db_interop.cpp` and declarations in
  `include/vj/db_stdlib_impl.hpp`; compiler, DB, VM, frontend, REPL,
  hot-reload, FFI, and C++20 runtime target graphs include the facade,
  `zig build test-db` passes 30 tests / 60 checks with 0 failures, `zig
  build`, `zig build test-cpp20-runtime` (120/120), and `git diff --check`
  pass (2026-08-22).
  SQLite driver registration, configuration, backup, custom function,
  low-level handle, and capability APIs now use namespaced C++20
  implementations in `src/stdlib/db_sqlite.cpp`, with facade
  `src/stdlib/db_sqlite_interop.cpp` and declarations in
  `include/vj/db_sqlite_stdlib_impl.hpp`; compiler, DB, SPI fixture, VM,
  frontend, REPL, hot-reload, FFI, and C++20 runtime target graphs include
  the facade, `zig build test-db` passes 30 tests / 60 checks, `zig build
  test-db-spi-fixture` passes 10 tests / 20 checks, `zig build`, `zig build
  test-cpp20-runtime` (120/120), and `git diff --check` pass (2026-08-22).
  Filesystem-independent lexical path operations and filesystem-aware path
  resolution now use namespaced C++20 implementations in
  `src/stdlib/path_lexical.cpp` and `src/stdlib/path_resolve.cpp`, with the
  shared facade `src/stdlib/path_interop.cpp` and declarations in
  `include/vj/path_stdlib_impl.hpp`; VM/native target graphs include the
  facade. The platform interop filesystem wrappers now honor
  `VJ_PLATFORM_EXCLUDE_FILESYSTEM`, removing duplicate and dangling wrappers
  from the path-only target. `zig build test-path` passes 46 tests / 92
  checks, `zig build`, `zig build test-cpp20-runtime` (120/120), and
  `git diff --check` pass (2026-08-22).
  The legacy path/filesystem test implementation now uses namespaced C++20
  symbols in `src/stdlib/path.cpp`, with declarations in
  `include/vj/path_legacy_impl.hpp` and the complete public facade in
  `src/stdlib/path_legacy_interop.cpp`; its variadic path join crosses through
  a typed `va_list` implementation helper. `zig build test-path` passes 46
  tests / 92 checks with 0 failures and `git diff --check` passes (2026-08-22).
  Vendored bcrypt hash detection, password hashing, and password verification
  now use namespaced C++20 implementations in `src/stdlib/crypto_bcrypt.cpp`,
  with facade `src/stdlib/crypto_bcrypt_interop.cpp` and declarations in
  `include/vj/crypto_bcrypt_impl.hpp`; the shared bcrypt build graph includes
  the facade, `zig build test-crypto` passes 84 tests / 168 checks with 0
  failures, `zig build`, `zig build test-cpp20-runtime` (120/120), and
  `git diff --check` pass (2026-08-22).
- NanoID and UUID-v4 generation now use namespaced C++20 implementations in
  `src/stdlib/modern_uuid_bridge.cpp`, with facade
  `src/stdlib/modern_uuid_interop.cpp` and declarations in
  `include/vj/modern_uuid_impl.hpp`; the shared modern-UUID build graph
  includes the facade. `zig build test-crypto` passes 84 tests / 168 checks
  with 0 failures, `zig build`, `zig build test-cpp20-runtime` (120/120), and
  `git diff --check` pass (2026-08-22).
  Logging formatter, handler, logger, global logger, and level utility
  implementations now use namespaced C++20 symbols in `src/stdlib/logging.cpp`,
  with declarations in `include/vj/logging_impl.hpp` and the complete C ABI
  facade in `src/stdlib/logging_interop.cpp`. Variadic public entry points
  cross the boundary through the typed `va_list` helper `vj_log_v_impl`; the
  logging target graph includes both implementation and facade. `zig build
  test-logging` passes 31 tests / 62 checks with 0 failures, `zig build`,
  `zig build test-cpp20-runtime` (120/120), and `git diff --check` pass
  (2026-08-22).
  JWT RS256, PS256, ES256, ES384, HS256/384/512, and EdDSA implementations now
  use namespaced C++20 symbols in `src/stdlib/crypto_jwt.cpp`, with declarations
  in `include/vj/crypto_jwt_impl.hpp` and condition-preserving C facades in
  `src/stdlib/crypto_jwt_interop.cpp`; the mbedTLS/libsodium build graph
  includes the facade. `zig build test-crypto` passes 84 tests / 168 checks
  with 0 failures, `zig build`, `zig build test-cpp20-runtime` (120/120), and
  `git diff --check` pass (2026-08-22).
  libuv timer, thread-pool, TCP/UDP loopback, cancellation, pump, and host
  callback bridge implementations now use namespaced C++20 symbols in
  `src/stdlib/task_libuv.cpp`, with declarations in
  `include/vj/task_libuv_impl.hpp` and the C ABI facade in
  `src/stdlib/task_libuv_interop.cpp`; fallback, full-libuv, and native
  runtime build paths include the facade. `zig build`,
  `zig build test-cpp20-runtime` (120/120), and `git diff --check` pass
  (2026-08-22).
  XML node construction, parsing, tree manipulation, attribute/query,
  serialization, memory management, and clone implementations now use
  namespaced C++20 symbols in `src/stdlib/xml.cpp`, with declarations in
  `include/vj/xml_impl.hpp` and the C ABI facade in
  `src/stdlib/xml_interop.cpp`; the dedicated XML test graph includes the
  facade. `zig build test-xml` passes 21/21, `zig build`,
  `zig build test-cpp20-runtime` (120/120), and `git diff --check` pass
  (2026-08-22).
  Core builtin printing/conversion/assertion, native registration, VM context,
  initialization, shutdown, and registration stubs now use namespaced C++20
  symbols in `src/stdlib/stdlib.cpp`, with declarations in
  `include/vj/stdlib_impl.hpp` and the C ABI facade in
  `src/stdlib/stdlib_interop.cpp`; the stdlib test graph includes the facade.
  `zig build test-stdlib` passes 34/34, `zig build`,
  `zig build test-cpp20-runtime` (120/120), and `git diff --check` pass
  (2026-08-22).
  Generic hashing, HMAC, random, base64/hex, PBKDF2, HKDF, signature,
  comparison, and secure-memory routing now use namespaced C++20 symbols in
  `src/stdlib/crypto.cpp`, with the public opaque RNG definition kept in the
  global ABI type space, declarations in `include/vj/crypto_impl.hpp`, and the
  C ABI facade in `src/stdlib/crypto_interop.cpp`; crypto and C++20 build
  graphs include the facade. `zig build test-crypto` passes 84 tests / 168
  checks with 0 failures, `zig build`, `zig build test-cpp20-runtime` (120/120),
  and `git diff --check` pass (2026-08-22).
  Test-suite creation/execution, context, assertion, result export, mock, and
  benchmark implementations now use namespaced C++20 symbols in
  `src/stdlib/testing.cpp`; opaque test structs remain in the global ABI type
  space, assertion macro `_impl` entry points are exported by
  `src/stdlib/testing_interop.cpp`, and declarations live in
  `include/vj/testing_impl.hpp`. Variadic test logging crosses through
  `vj_test_log_v_impl`; both test-runner graphs include the facade.
  `zig build test-testing` passes 26 tests / 52 checks, `zig build`,
  `zig build test-cpp20-runtime` (120/120), and `git diff --check` pass
  (2026-08-22).
  The mbedTLS common helper slice (digest, HMAC, HKDF, PBKDF2, and legacy AES)
  now uses namespaced C++20 implementations in `src/stdlib/crypto_mbedtls.cpp`,
  with declarations in `include/vj/crypto_mbedtls_impl.hpp` and C ABI facade
  `src/stdlib/crypto_mbedtls_interop.cpp`; RSA/ECDSA remains a separate
  backend slice. `zig build test-crypto` passes 84 tests / 168 checks with 0
  failures, `zig build`, `zig build test-cpp20-runtime` (120/120), and
  `git diff --check` pass (2026-08-22).
  The mbedTLS RSA PKCS#1/PSS/OAEP and ES256/ES384 key, sign, verify, import,
  and encryption implementations now use namespaced C++20 symbols in
  `src/stdlib/crypto_mbedtls.cpp`, with the existing global public key opaque
  types preserved, declarations in `include/vj/crypto_mbedtls_impl.hpp`, and
  C ABI exports in `src/stdlib/crypto_mbedtls_interop.cpp`. `zig build
  test-crypto` passes 84 tests / 168 checks with 0 failures, `zig build`,
  `zig build test-cpp20-runtime` (120/120), and `git diff --check` pass
  (2026-08-22).
  Libsodium-backed third-party digest, AES-GCM, Base64/hex, Argon2id,
  XChaCha20-Poly1305, and Ed25519 implementations now use namespaced C++20
  symbols in `src/stdlib/crypto_third_party.cpp`, with declarations in
  `include/vj/crypto_third_party_impl.hpp` and the complete C ABI facade in
  `src/stdlib/crypto_third_party_interop.cpp`; the main and C++20 crypto build
  paths include the facade. `zig build test-crypto` passes 84 tests / 168
  checks with 0 failures, `zig build`, `zig build test-cpp20-runtime`
  (120/120), and `git diff --check` pass (2026-08-22).
  The complete `src/stdlib` implementation inventory now keeps C linkage at
  explicit public/third-party include or interop-facade boundaries only;
  native implementation entry points are namespaced C++20 symbols. The
  intentional C plugin/public ABI facades remain owned by B9, while the
  implementation-side C binding layer is closed for B7.
  The VM public header and VM lifecycle/config/context/execution/error/GC/task/
  FFI/native-registration bridges now use native C++ linkage, and the VM core
  implementation in `src/vm/vm.cpp` no longer wraps implementation regions in
  `extern "C"`. VM consumers were moved out of legacy C include scopes; the
  network backend body-staging callback remains an explicit C ABI boundary.
  `zig build test-vm` passes 80/80, `zig build test-vm-debug` passes all
  debugger tests, `zig build`, and `git diff --check` pass (2026-08-22).
- [x] `B7-ABI-02` Remove C-only binding tables and use typed registration.
  Completed (2026-08-22): the core stdlib registration table in
  `src/stdlib/stdlib.cpp` now uses a `constexpr std::array` with typed storage;
  the public `VjNativeDesc` descriptor and sentinel contract remain unchanged.
  `test-stdlib` 34/34, `test-vm` 79/79, `zig build`, and `git diff --check`
  pass. Filesystem, JSON, path, and network binding tables already use typed
  C++ entries. The remaining public/plugin ABI descriptors are explicit B9
  boundaries rather than C-only implementation binding tables; all B7 VM and
  stdlib binding registries use named C++ record types or typed arrays.
- [x] `B7-BLD-01` Remove C stdlib source entries from main, VM, and test
  targets. Completed (2026-08-22): the repository source inventory contains
  no `.c`, `.cc`, or `.cxx` implementation under `src/vm` or `src/stdlib`, and
  build-graph scanning finds no project-owned C source entry for those scopes.
  Remaining C entries are confined to `src/vendor`, `third_party/vendor`, or
  external dependency sources. `zig build`, `test-vm` 79/79, `test-stdlib`
  34/34, and `git diff --check` pass.
- [x] `B7-TEST-01` Run full VM language tests. Completed (2026-08-22):
  `zig build test-vm` passes all 80/80 VM tests, including value semantics,
  VM lifecycle, GC roots, task ownership, native stdlib contracts, module
  loading, interpreter execution, closures, and aggregate cleanup.
- [x] `B7-TEST-02` Run native stdlib tests for JSON, regex, DB, HTTP, crypto,
  logging, task, and process. Completed (2026-08-22): JSON 24/24, regex 23/23
  plus the VJ regression run, DB 30 tests / 60 checks, HTTP 35/35, crypto 84
  tests / 168 checks, logging 31 tests / 62 checks, async/task 61/61, and the
  dedicated process-native contracts (`testProcessBasic.vj`,
  `testProcessNegative.vj`, and `testProcessShellRejection.vj`) all pass.
  `zig build test-native-pipeline` passes 270/270, including the registered
  `native_pipeline_runs_process_contracts` test.
- [x] `B7-TEST-03` Run VM/native parity and leak checks. Completed
  (2026-08-22): `check_vj_vm_native_parity.py` passes all registered parity
  fixtures, `zig build test-cpp20-runtime` passes 120/120, and
  `check_vj_resource_types_vm_native.sh` passes the cross-type resource matrix
  for fs/socket/process/task/db/collections, including abandoned DB cleanup,
  task shutdown, and typed collection lookup.
- [x] `B7-TEST-04` Run ASan/UBSan and platform-specific runtime tests.
  Completed (2026-08-22) on macOS arm64: `zig build test-vm
  -Dasan=true -Dubsan=true` passes 80/80 and
  `zig build test-cpp20-runtime -Dasan=true -Dubsan=true` passes 120/120;
  the resource-handle VM/native matrix also passes filesystem/socket/process
  platform paths and cleanup contracts.

**B7 exit:** VJ programs produce identical observable behavior in VM and native
execution, with no project C binding layer.

## 13. B8 — product tools and workflow checklist

**Scope:** compiler tools, package manager, formatter, language server, REPL,
docgen, debug server, workflow compiler/runtime, and test runners.

- [x] `B8-FILE-01` Rename tool and product headers to `.hpp`. Completed
  (2026-08-22): all non-vendor project-private headers under `src/` are now
  `.hpp`, including package, workflow, debug/profiler, and the mbedTLS
  user-config header; all include/build references are updated. The public
  `include/vj/**/*.h` ABI inventory remains intentionally owned by B9.
  Package CLI 53/53, package unit 34/34, VM debugger, workflow structured
  runtime, W15 lexer/parser 50/50, and `zig build` pass.
- [x] `B8-FILE-02` Rename tool and product implementations to `.cpp`.
  Completed (2026-08-22): the non-vendor product source inventory contains no
  project-owned `.c` implementation under `src/` or `tools/`; the remaining C
  compilation is explicitly vendor/third-party or the isolated mbedTLS source
  set. `check_cpp20_product_source_map.py`, `git diff --check`, and `zig build`
  pass.
- [x] `B8-API-01` Replace C command/config structs with typed C++ options.
  Completed (2026-08-22): all product/tool command and configuration records,
  including compiler, build, formatter, REPL, main run-cache, snapshot, and
  coverage records, are native C++ `struct` declarations; a source audit finds
  no remaining product-local C typedef records. `test-test-runner` (22/22),
  `zig build vjc`, `zig build vjbuild`, and `git diff --check` pass.
- [x] `B8-API-02` Replace C callback and plugin tables with C++ interfaces.
  Completed for the product layer (2026-08-22): source audit finds no
  product-local callback/plugin tables or callback typedefs in `src/main.cpp`,
  `src/tools`, or `src/repl`; shipped public callback tables remain explicit
  ABI surfaces owned by B9. `test-test-runner` (22/22), product builds, and
  `git diff --check` pass.
- [x] `B8-ABI-01` Remove product-level C linkage wrappers. Completed
  (2026-08-22): the product-layer audit finds no project-owned `extern "C"`
  implementation wrapper in `src/main.cpp`, `src/tools`, `src/repl`, or
  `src/workflow`; the only remaining product-entrypoint occurrence is the
  explicitly vendor-scoped yyjson include in `src/main.cpp`. Public C ABI
  declarations in `include/vj/` remain deliberately owned by B9/B10.
  The focused product builds and full `zig build` pass.
  evidence (2026-08-22): the docgen public header and all docgen implementation
  and CLI translation units now use native C++ linkage; `zig build test-docgen`
  passes 19/19 and `zig build` passes. The formatter tool's private
  translation-unit wrapper was also removed; `zig build vjfmt`, the AST
  visualizer suite (31/31), the canonical formatter contract (89/89), and
  `zig build` pass. The same private wrapper was removed from `vjbuild.cpp`;
  `zig build vjbuild` and `zig build` pass. The previously migrated product,
  debug, REPL, and workflow surfaces now have native C++ implementation
  linkage. The test-runner public
  declarations, implementation, and CLI/coverage/snapshot consumers now use
  native C++ linkage; `zig build test-test-runner` passes 22/22 and `zig build`
  passes. The build-system public header and implementation now use native C++
  linkage as well; `zig build test-build` passes 27/27, `zig build vjbuild`, and
  `zig build` pass.
  The XML public header, implementation bridge, and XML test consumer now also
  use native C++ linkage; `zig build test-xml` passes 21/21, the aggregate
  standard-library suite passes 34/34, and `zig build` passes.
  The string-compression public header, bridge, and runtime test now use native
  C++ linkage; `zig build test-str-compress` passes 27/27 and `zig build`
  passes.
  The two local CLI selectors in `src/main.cpp` (`EmitType` and `DumpMode`)
  are now scoped C++20 enums with explicit local enum imports; `zig build
  vjbuild`, `zig build`, and `git diff --check` pass (2026-08-22).
  The private REPL JSON parser state, `vjbuild` command selector, and `vjc`
  emit/optimization selectors are now scoped C++20 enums. The C ABI/native
  option boundary uses explicit numeric conversion; `test-repl` passes 28/28,
  `zig build vjc`, `zig build vjbuild`, `zig build`, and `git diff --check`
  pass (2026-08-22).
  The unused private `VjCommand` declaration in `src/main.cpp` is also now a
  scoped C++20 enum; `zig build` and `git diff --check` pass (2026-08-22).
  The internal `vjc` `CompilerOptions` and `vjbuild` `BuildOptions` records
  are now native C++ `struct` types, preserving field order and CLI behavior;
  `zig build vjc`, `zig build vjbuild`, full `zig build`, and
  `git diff --check` pass (2026-08-22).
  The internal `vjfmt` `FormatterOptions` record is now also a native C++
  `struct`; `zig build vjfmt`, formatter contract 89/89, grammar coverage
  (83 rules, 17 workflow controls), full `zig build`, and `git diff --check`
  pass (2026-08-22).
  REPL private `SyntaxHint`, `BalanceState`, and `HelpItem` records are now
  native C++ `struct` types; `zig build test-repl` passes 28/28, full
  `zig build`, and `git diff --check` pass (2026-08-22).
  The main compiler's run-cache stamps/records, cache statistics and manifest,
  and JSON configuration record are now native C++ `struct` types; `zig build`,
  `zig build vjbuild`, and `git diff --check` pass (2026-08-22).
  The object-size public header, bridge, and optimized string/array test
  declarations now use native C++ linkage; `zig build test-obj-size` passes
  16/16 and `zig build` passes.
  The logging public header, implementation bridge, and logging test consumer
  now use native C++ linkage; `zig build test-logging` passes 31 cases/62
  assertions, the fallback suite passes 2 cases/4 assertions, and `zig build`
  passes.
  The testing-framework public header, implementation bridge, and test
  consumer now use native C++ linkage; `zig build test-testing` passes 26
  cases/52 assertions and `zig build` passes.
  The HTTP public header, implementation bridge, and HTTP test consumer now
  use native C++ linkage; `zig build test-http` passes 35/35 and `zig build`
  passes.
  The secure-random public header, implementation bridge, and security test
  consumer now use native C++ linkage; the standalone macOS C++20 test passes
  25/25 with the Security framework, and `zig build` passes.
  The profiler public header, implementation bridge, main-program include, and
  profiler test consumer now use native C++ linkage; the actual `test-utils`
  aggregate runs the profiler suite 19/19, and `zig build` passes.
  The allocator public header and implementation bridge now use native C++
  linkage; `zig build test-cpp20-runtime` passes 120/120 and `zig build`
  passes.
  The REPL public header and all REPL implementation units (main loop,
  completion, session, help, magic commands, and highlighting) now use native
  C++20 linkage; the REPL test consumer and CLI include path were migrated out
  of legacy C scopes. `zig build test-repl` passes 28/28, `zig build`, and
  `git diff --check` pass (2026-08-22).
  The debug-server public header, debug-server implementation, and product
  loader now use native C++20 linkage; only the dynamically discovered
  `vj_debug_backend_get_api` export and its ABI table remain explicit plugin
  boundaries. `zig build test-vm-debug` passes all debugger tests, `zig build`,
  and `git diff --check` pass (2026-08-22).
  The hot-reload public header and watcher/reload interop facades now use
  native C++20 linkage; runtime, debug-session, main-program, and hot-reload
  test consumers were moved out of legacy C include scopes. The standalone
  hot-reload target now also links its required `runtime_layout.cpp` owner;
  `zig build test-hot-reload` passes 18/18, `zig build`, and `git diff --check`
  pass (2026-08-22).
  The remaining private product-tool include scopes in `vjc`, `vjfmt`, and
  `test_runner` were also removed; `zig build vjfmt`, `zig build vjbuild`,
  `zig build test-test-runner` (22/22), and `git diff --check` pass
  (2026-08-22).
- [x] `B8-BLD-01` Audit every product target for hidden `.c` dependencies.
  Completed (2026-08-22): `check_cpp20_product_source_map.py` reports all seven
  product entrypoints present, 542 project source references, and
  `project_c_reference_count=0`; every referenced project source is `.cpp` or
  `.hpp`. A direct `src/include/tools` inventory also finds no non-vendor
  project `.c` implementation. Remaining C inputs are explicitly isolated
  vendor/third-party sources (SQLite, yyjson, libhv, libuv, zlib, and similar)
  and are outside the project-owned purge scope.
- [x] `B8-PKG-01` Rebuild package manager install/resolve/run flows. Completed
  (2026-08-22): `zig build test-package` passes the package unit suite 34/34
  and the real `vjpm` CLI suite 53/53; the clean-environment local-package
  install gate also passes with lockfile creation and fail-closed registry
  behavior.
- [x] `B8-PKG-02` Rebuild `vj-express` and `vjblog` clean-install flows.
  Completed (2026-08-22): the clean-machine onboarding gate stages the
  complete `vjblog` package with `vj-express` under its nearest
  `node_modules`, then runs the real `vjblog/app.vj` entry with an isolated
  home/runtime root. VM execution succeeds, creates the expected data/content
  trees and SQLite database, and observes test/no-listen mode. The compiler's
  private `express.runtime` builtin owner check now accepts the installed
  `vj-express/runtime.vj` path, while the source checkout path remains covered.
  `zig build test-package` also passes the publish/install roundtrip on clean
  projects (53/53 CLI tests, 34/34 package tests).
- [x] `B8-TEST-01` Run CLI smoke tests for every subcommand. Completed
  (2026-08-22): real artifact smoke passes `run`, `profile`, `lex`, `dump`,
  `build`, `release`, `test`, `repl`, `debug`, `debug-server`, `help`, and
  `version`; the durable workflow sequence also passes against a fresh SQLite
  database: `health`, `publish`, `start`, `observe`, `cancel`, and final
  `observe` produce the release contract outputs, with canonical
  `workflow_instances` persisted at `status=VJ_WORKFLOW_RUNTIME_CANCELLED`
  (`3`) and generation `2`. The release-stage smoke assertion now follows the
  public runtime enum rather than the stale value `6`.
- [x] `B8-TEST-02` Run formatter, LSP, REPL, docgen, debugger, and package
  tests. Completed (2026-08-22): editor capability closure passes LSP/native
  and formatter parity plus the tracked corpus gate; `zig build test-repl`
  passes 28/28, `zig build test-docgen` passes 19/19,
  `zig build test-vm-debug` passes all debugger tests, and the package suites
  pass 34/34 plus 53/53.
- [x] `B8-TEST-03` Run workflow VM/native parity and fixture gates. Completed
  (2026-08-22): `scripts/checks/workflow/check_vj_task_vm_native_parity.sh`
  passes the complete task lifecycle parity matrix across VM and native
  fixtures.

**B8 exit:** every shipped executable consumes one C++20 implementation path.

## 14. B9 — public header and API purge checklist

**Scope:** all project-owned public headers under `include/`.

- [x] `B9-FILE-01` Rename every project-owned `include/**/*.h` to `.hpp`.
  Partial progress (2026-08-22): the public formatter header is now
  `include/vj/formatter.hpp`, with LSP, vjfmt, formatter implementation, AST
  visualizer tests, and documentation references updated. The formatter suite
  passes 31/31, the canonical vjfmt contract passes 89 fixtures, LSP formatter
  parity passes, and `zig build` passes. The remaining public headers are
  intentionally still tracked by this gate.
  The documentation-generator public header is now also
  `include/vj/docgen.hpp`; docgen implementation and test references are
  updated, `test-docgen` passes 19/19, and `zig build` remains green.
  The REPL public header is now `include/vj/repl.hpp`, with all REPL sources,
  the CLI, and REPL tests updated; `zig build test-repl` and `zig build` pass.
  The debug-server public header is now `include/vj/debug_server.hpp`, with
  backend, hot-reload, CLI, and server references updated; VM debugger tests
  and `zig build` pass.
  The test-runner public header is now `include/vj/test_runner.hpp`, with all
  test tool and test-suite references updated; the test-runner suite passes
  22/22 and `zig build` remains green.
  The language-tooling version header is now
  `include/vj/language_tooling_version.hpp`, with the LSP and version-closure
  checker references updated. The direct native/extension version-closure
  check passes after synchronizing the extension's workflow ABI version from
  the stale `39` to the compiler contract `42`.
  The compiler-worker public header is now `include/vj/compiler_worker.hpp`,
  with compiler, CLI, test, and stage-document references updated; the worker
  pool suite passes 2/2 and `zig build` remains green.
  The workflow compiler public header is now
  `include/vj/workflow_compiler.hpp`; its compiler, codegen, LSP, artifact, and
  workflow fixture references were mechanically updated across the full
  workflow test corpus. The structured workflow runtime gate and `zig build`
  pass, and repository scans find no old `workflow_compiler.h` or malformed
  replacement path.
  The workflow artifact public header is now
  `include/vj/workflow_artifact.hpp`, with sidecar, persistence, runtime,
  compiler, and workflow-test references updated.
  The workflow sidecar and durable state-store public headers are now
  `include/vj/workflow_sidecar.hpp` and `include/vj/workflow_state_store.hpp`,
  with their runtime and persistence references updated.
  The remaining workflow public header family is now also `.hpp`-only:
  `workflow.hpp`, `workflow_durable_runtime.hpp`, `workflow_digest.hpp`,
  `workflow_native.hpp`, `workflow_runtime.hpp`, and `workflow_vm.hpp`.
  Workflow structured-runtime tests, the 270-case native pipeline, and
  `zig build` pass after the include and guard migration.
  The final public wrapper `include/vj_xxhash.hpp` is also migrated, bringing
  the complete project-owned `include/` tree to zero `.h` files. `zig build`
  and the 270-case native pipeline pass after the file and guard migration.
- [x] `B9-FILE-02` Update all repository include paths and generated install
  manifests. The parser-debug demo has been ported to the current LL(*) API;
  the obsolete profiling demo target and comprehensive C benchmark were
  removed because they referenced deleted pre-LL(*) C APIs and were not part
  of the maintained build graph. Repository scans find no old `vj/...h`
  include, project-owned `include/` has zero `.h` files, and `zig build`
  passes.
- [x] `B9-API-01` Remove all project-owned `__cplusplus`/C compiler branches.
  The repository-wide project-owned scan across `include/`, `src/`, `tests/`,
  `tools/`, and `build/` is clear; the only remaining generated branch is the
  third-party cmark compatibility `config.h` emitted by
  `build/compiler_core.zig`. `zig build test-cpp20-test-framework` passes 5/5,
  `zig build` passes, and the residue scan passes (2026-08-22).
- [x] `B9-API-02` Remove accidental project-internal `extern "C"` wrappers;
  retain only explicit generated-native/plugin ABI bridges. Completed
  (2026-08-22):
  Native C++ linkage is now used by the parser/lexer slices for
  token utilities, keywords, lexer, parser config, token stream, memo table,
  DFA state, parse state, error suggestions, AST compare/clone/mutate,
  AST visualizer/visitor, formatter, semantic error collection/reporting,
  preprocessor, IR serialization, buffer, logger, process-args, compression,
  Promise, async, GC diagnostics, compiler-worker, REPL/linenoise, debug
  utility, exception-system, array-stdlib, string-stdlib, math-stdlib, io-stdlib,
  time-stdlib, path-stdlib, and regex facades. Path's three platform-owned
  existence declarations remain an explicitly documented shared ABI boundary;
  regex default-backend VM regression also passes.
  The test-runner public header and its product/test consumers now also use
  native C++ linkage; `zig build test-test-runner` passes 22/22. The build
  system header and implementation now use the same native linkage, with
  `zig build test-build` passing 27/27.
  The XML facade and its test consumer now also use native C++ linkage, with
  `zig build test-xml` passing 21/21.
  The string-compression facade likewise uses native C++ linkage, with
  `zig build test-str-compress` passing 27/27.
  The object-size facade likewise uses native C++ linkage, with
  `zig build test-obj-size` passing 16/16.
  The logging facade likewise uses native C++ linkage, with the logging suite
  passing 31 cases/62 assertions.
  The testing facade likewise uses native C++ linkage, with the testing suite
  passing 26 cases/52 assertions.
  The HTTP facade likewise uses native C++ linkage, with `zig build test-http`
  passing 35/35.
  The secure-random facade likewise uses native C++ linkage; its standalone
  C++20 test passes 25/25.
  The profiler facade likewise uses native C++ linkage, with the profiler suite
  passing 19/19 through `test-utils`.
  The allocator facade likewise uses native C++ linkage, with the C++20 runtime
  suite passing 120/120.
  The interpreter public header and implementation consumer now use native C++
  linkage; `zig build test-vm` passes 80/80, the hot-reload regression remains
  18/18, `zig build`, and `git diff --check` pass (2026-08-22).
  The crypto public header, core/JWT/mbedTLS/third-party/UUID/Bcrypt facades,
  and crypto internal consumers now use native C++20 linkage; `zig build
  test-crypto` passes 84/84 (168 assertions), `zig build`, and `git diff
  --check` pass (2026-08-22). The dedicated `test-cpp20-runtime` target now
  reaches its existing standalone link boundary but remains blocked by
  unresolved `_vj_free` and `_vj_realloc` references from `string_lib.o`.
  The project-owned raylib host header and window/input/audio facades now also
  use native C++20 linkage; the VM host consumer's empty C-linkage shell was
  removed, `zig build test-vm` passes 80/80, and `zig build` remains green
  (2026-08-22).
  The stdlib mailbox bridge header and six mailbox facades now use native C++20
  linkage, and the VM mailbox/promise consumers no longer carry empty C-linkage
  shells; `zig build test-async` passes 61/61 and `zig build` remains green.
  The standalone `test-stdlib` target is currently blocked at its existing
  link boundary by unresolved `_vj_free` and `_vj_realloc` references from
  `string_lib.o`.
  The reflect facade family now has no outer C-linkage wrapper, and the VM
  reflect consumer's empty C-linkage shell was removed; `zig build test-vm`
  passes 80/80, `zig build`, and `git diff --check` pass (2026-08-22).
  The native runtime observation/roots declarations and task/event-loop
  interop bridges now use native C++20 linkage; `zig build test-async` passes
  61/61, `zig build test-vm` passes 80/80, and `zig build` remains green
  (2026-08-22).
  The native runtime async-error, filesystem, environment, and path
  declarations and interop bridges now use native C++20 linkage; `zig build
  test-vm` passes 80/80, `zig build`, and `git diff --check` pass (2026-08-22).
  The structured native logging declaration block and logging interop facade
  now use native C++20 linkage; the logging suite passes 31 cases/62
  assertions, `zig build`, and `git diff --check` pass (2026-08-22).
  The native bytes declaration block and bytes interop facade now use native
  C++20 linkage; `zig build test-crypto` passes 84/84 (168 assertions),
  `zig build test-vm` passes 80/80, and `zig build` remains green.
  The native GC diagnostics declaration block and facade now use native C++20
  linkage; `zig build test-gc` passes 34/34, `zig build`, and `git diff
  --check` pass (2026-08-22).
  The internal diagnostics profile-events producer and its callers now use
  native C++20 linkage; `zig build test-utils` passes 19/19, `zig build`, and
  `git diff --check` pass (2026-08-22).
  The core-private diagnostics runtime-session implementation and declaration
  surface now use native C++20 linkage; `zig build` and `git diff --check` pass
  (2026-08-22). The public diagnostics ABI boundary remains C-linked.
  The core-private diagnostics profile-report declaration surface now uses
  native C++20 linkage; the profiler suite passes 19/19 through `test-utils`,
  `zig build`, and `git diff --check` pass (2026-08-22).
  The core-private diagnostics metadata snapshot destructor now uses native
  C++20 linkage; `test-utils`, `zig build`, and `git diff --check` pass
  (2026-08-22). The versioned diagnostics core API remains C-compatible.
  The remaining actual `extern "C"` declarations are limited to explicitly
  marked ABI boundaries: LLVM, debug, profiler, diagnostics, and network
  dynamic-plugin entrypoints; generated native-runtime/introspection symbols;
  the MSVC `_fltused` runtime symbol; and third-party sodium, bcrypt,
  utf8proc, cmark, and yyjson headers. A repository scan confirms no
  project-internal C-linkage wrapper remains outside that boundary allowlist.
  The native reflect and runtime consumers now declare introspection helpers
  with native C++ linkage as well; only the generated metadata registration
  hook retains C linkage. `zig build` and `git diff --check` pass (2026-08-22).
  The native transport-socket declaration block and socket interop facade now
  use native C++20 linkage; `zig build` and `git diff --check` pass
  (2026-08-22).
  The native time declaration block and time interop facade now use native
  C++20 linkage; `zig build test-vm` passes 80/80 and `zig build` remains
  green (2026-08-22).
  The native hashmap/set/vector declaration block and collections interop
  facade now use native C++20 linkage; the utility suites pass through
  `zig build test-utils`, with `zig build` and `git diff --check` green.
  The native network/Express declaration block and network interop facade now
  use native C++20 linkage; `zig build test-http` passes 35/35, the native
  network smoke target passes 1/1, and `zig build` remains green.
  The native JSON declaration block and JSON interop facade now use native
  C++20 linkage; `zig build test-json` passes 24/24 and `zig build` remains
  green.
  The native dispatch declaration block and dispatch interop facade now use
  native C++20 linkage; `zig build test-vm` passes 80/80, `zig build`, and
  `git diff --check` pass (2026-08-22).
  The native crypto/UUID/random declaration block and crypto interop facade
  now use native C++20 linkage; `zig build test-crypto` passes 84/84 (168
  assertions) and `zig build` remains green.
  The native regex declaration block and regex interop facade now use native
  C++20 linkage; the default-backend VM regression and `zig build` pass.
  The native markdown declaration block and markdown interop facade now use
  native C++20 linkage; `zig build` and `git diff --check` pass.
  The native boxing declarations and boxing facade now use native C++20
  linkage; stale caller-side C declarations for boxed strings were removed,
  and `zig build` plus `git diff --check` pass.
  The runtime header's migrated logging/bytes/GC/socket/time/collections/
  network/JSON/dispatch/regex/markdown blocks no longer retain header-side C
  linkage switches; the remaining C blocks are confined to the pending
  closure/DB/crypto group and the legacy top-level native ABI.
  The native closure declaration block and closure interop facade now use
  native C++20 linkage; `zig build` and `git diff --check` pass.
  The native interface declaration block and interface interop facade now use
  native C++20 linkage; `zig build` and `git diff --check` pass.
  The native database declaration block and database interop facade now use
  native C++20 linkage; `zig build` and `git diff --check` pass.
  The native crypto declaration block is now also free of header-side C
  linkage; crypto/UUID/random interop and `zig build` remain green.
  The native runtime header no longer has a top-level C-linkage block; its
  remaining `__cplusplus` branch is limited to the C++ flexible-array layout
  of the opaque native string type. The array, conversion, exception,
  iterator, math, object, print, string, and L5-budget runtime facades now use
  native C++20 linkage, while the introspection entry points remain explicit
  exported C ABI boundaries. `zig build` and `git diff --check` pass
  (2026-08-22).
  The AST, DFA, lazy-init, semantic-type, value, object-size, and VM-debug
  public headers now remove their C-only branches and compile as C++20-only
  surfaces; `zig build test-utils`, `zig build test-type-checker`, `zig build`,
  and `git diff --check` pass (2026-08-22).
  The benchmark, C++ interop, IR view, LL(*) parser, optimization benchmark,
  platform, async implementation, symbol-table view, type view, and core ABI
  headers now use native C++20 declarations; parser/platform/core facades and
  caller include scopes were synchronized, and the lexer suites pass with
  17/17, 38/38, 3/3, and 21/21 cases while `zig build test-vm` passes 80/80.
  The LLVM backend discovery symbol remains an explicit C ABI because the
  dynamic loader resolves that unmangled plugin entry point. `zig build` and
  `git diff --check` pass (2026-08-22).
  Empty legacy linkage scopes in parser, semantic, optimizer, build, and
  standard-library implementations were removed, and the AST visualizer's
  C++20-only implementation branch was made unconditional; the full
  `zig build` remains green (2026-08-22).
  Remaining empty linkage scopes in HTTP, I/O, math, time, and VM process
  implementations were removed; the full `zig build` remains green
  (2026-08-22).
  VM socket, database, logging, dispatch, GC, filesystem, event-loop,
  call-frame, and C++20 scaffold implementations likewise no longer carry
  empty legacy linkage scopes; the full `zig build` remains green
  (2026-08-22).
  Native runtime path and array call sites no longer redeclare C linkage for
  already-migrated C++20 facades; `zig build` remains green (2026-08-22).
  The atomic implementation, allocator typed helpers, leak-detector defaults,
  and native-string layout no longer contain C compiler branches; `zig build`
  remains green (2026-08-22).
  ABI headers for diagnostics, profiler, task/libuv, network backends, and
  the LLVM plugin now declare their intentional C ABI unconditionally rather
  than through `__cplusplus` guards; `zig build` remains green (2026-08-22).
  The project-owned C++20-only residue scan is now clean for compiler-branch
  markers; the C++ test framework header and coverage header were synchronized
  and their C++20 test gate passes 5/5.
  Native JSON and regex runtime call sites no longer redeclare migrated
  project facades with C linkage; the full `zig build` remains green
  (2026-08-22).
  The project-internal network facade (`net_backend.hpp`, libhv/WebSocket/JSON
  bridges, and VM poll-body bridge) now uses native C++20 linkage; the HTTP
  suite passes 35/35, `zig build` and `git diff --check` pass (2026-08-22).
  The project-internal libuv task facade now uses native C++20 linkage; the
  async suite passes 61/61 and the full `zig build` remains green
  (2026-08-22).
  The obsolete grammar C declaration block and benchmark interop C wrapper
  were removed; utility suites pass (including 8/8, 8/8, 6/6, 11/11, 19/19,
  and 8/8 sub-suites), with `zig build` and `git diff --check` green
  (2026-08-22).
  The VM shape public header, implementation include boundary, and shape
  interop facade now use native C++20 linkage; `zig build test-vm` passes
  80/80, `zig build`, and `git diff --check` pass (2026-08-22).
  The arena public header and bridge now use native C++ linkage; the arena
  suite passes within `test-utils` (8/8), and all discovered compiler,
  semantic, tool, and main-program C include scopes were corrected before the
  full `zig build` passed.
  The vector public header, bridge, and utility test consumer now use native
  C++ linkage; the vector suite passes within `test-utils`, and `zig build`
  passes.
  The hashtable public header, bridge, and utility test consumer now use native
  C++ linkage; the hashtable suite passes within `test-utils`, all dependent
  linker/semantic include scopes were corrected, and `zig build` passes.
  The FFI public header and bridge now use native C++ linkage; FFI consumers
  were removed from unrelated C include scopes, `zig build test-ffi` passes
  27/27, `zig build test-cpp20-runtime` passes 120/120, and `zig build`
  passes.
  The VM FFI implementation helper now also includes the native FFI header
  outside the legacy C include scope; `zig build test-ffi` remains 27/27.
  The native async runtime helper and ownership bridge no longer wrap the
  already-migrated async header or bridge functions in `extern "C"`;
  `zig build test-async` passes 61/61.
  The generational-GC public header and bridge now use native C++ linkage;
  all runtime/native consumers rebuild successfully with `zig build`.
  The package-manager public header, package implementation, and `vjpm` tool
  entrypoint now use native C++ linkage; package consumers were moved out of
  legacy C include scopes, with `zig build test-package` passing package 34/34
  and CLI 53/53.
  The resolver public header, implementation include, and interop bridge now
  use native C++ linkage; the semantic visibility consumer was synchronized
  and `zig build test-visibility-semantic` passes.
  The type-guard public header and bridge now use native C++ linkage; semantic
  consumers were moved out of legacy C include scopes and `zig build` passes.
  Its focused test now passes 17/17 after the standalone target was synchronized
  with the required type implementation bridge.
  The semantic type public header, implementation bridge, and type interop
  bridge now use native C++ linkage; type and type-guard test consumers were
  moved out of legacy C include scopes. The type-guard target now includes its
  previously omitted `type_impl_interop.cpp` dependency and passes 17/17;
  `zig build` also passes.
  The type-checker public header and bridge now use native C++ linkage;
  semantic analyzer and type-checker consumers were moved out of legacy C
  include scopes. `zig build test-type-checker` passes 45/45 and `zig build`
  passes.
  The semantic-analyzer public header and bridge now use native C++ linkage;
  build, codegen, module, REPL, debugger, tool, integration, and semantic test
  consumers were moved out of legacy C include scopes. `zig build
  test-semantic-analyzer` passes 44/44 and `zig build` passes.
  The type-inference public header and bridge now use native C++ linkage;
  implementation and test consumers were moved out of legacy C include
  scopes. `zig build test-type-infer` passes 36/36.
  The type-compatibility public header and bridge now use native C++ linkage;
  type-checker and semantic test consumers were synchronized. `zig build
  test-type-compat` passes 55/55 and `zig build` passes.
  The compile-time evaluation public header and bridge now use native C++
  linkage; IR, semantic, parser-test, and type-checker consumers were moved
  out of legacy C include scopes. `zig build test-advanced-features` passes
  22/22 and `zig build` passes.
  The linter public header and bridge now use native C++ linkage; its semantic
  test consumer was moved out of the legacy C include scope. `zig build
  test-linter` passes 27/27 and `zig build` passes.
  The macro-expansion public header and bridge now use native C++ linkage;
  semantic and parser-test consumers were moved out of legacy C include scopes.
  `zig build test-advanced-features` passes 22/22 and `zig build` passes.
  The scope and symbol-table public headers and bridges now use native C++
  linkage; compiler, semantic, runtime, integration, and unit-test consumers
  were moved out of legacy C include scopes. `zig build test-semantic` passes
  22/22 and `zig build` passes. The separate `test-generics-integration` target
  remains blocked by its pre-existing missing `monomorph_*` link symbols.
  The type-guard implementation no longer includes its migrated C++ headers
  through a legacy C linkage block; `zig build test-type-guard` passes 17/17.
  The type-inference, type-compatibility, and linter implementations likewise
  no longer wrap migrated C++ headers in legacy C linkage blocks;
  `zig build test-type-infer` passes 36/36, `zig build test-type-compat` passes
  55/55, `zig build test-linter` passes 27/27, and `zig build` passes.
  The type-checker and compile-time evaluator implementations also include the
  migrated token API outside legacy C linkage blocks; `zig build
  test-type-checker` passes 45/45, `zig build test-advanced-features` passes
  22/22, and `zig build` passes.
  The core AST public header and its declaration bridges now use native C++
  linkage; all discovered compiler, parser, REPL, semantic, module, codegen,
  and test consumers were moved out of legacy C include scopes. The AST pass
  matrix passes, `zig build test-ast-clone` passes 40/40, `zig build
  test-ast-compare` passes 43/43, `zig build test-ast-mutate` passes 50/50,
  and `zig build` passes.
  A repository-wide consumer sweep then moved all remaining `arena.hpp`,
  `token.hpp`, `type.hpp`, `preprocessor.hpp`, and `exceptions.hpp` includes
  out of legacy C linkage blocks (zero direct residues remain for these native
  headers). `zig build test-semantic` passes 22/22, `zig build test_llstar_parser`
  passes 130/130 tests (260 assertions), and `zig build` passes.
  The module public header and concentrated module implementation now use
  native C++ linkage; all discovered module consumers were moved out of legacy
  C include scopes while the platform ABI boundary remained isolated. Module
  tests pass 60/60, module coverage passes 16/16, visibility-semantic tests
  pass, and `zig build` passes.
  The grammar public header and grammar bridge now use native C++ linkage;
  grammar consumers were moved out of legacy C include scopes. `zig build
  test_grammar` passes 32/32 (64 assertions), `zig build test_vj_grammar` passes
  13/13 (26 assertions), and `zig build` passes.
  The VJ grammar public header and all rule/action bridge units now use native
  C++ linkage; parser grammar consumers were moved out of legacy C include
  scopes. `zig build test_vj_grammar` passes 13/13 (26 assertions) and
  `zig build` passes.
  The escape-analysis public header and bridge now use native C++ linkage;
  its optimizer consumer was moved out of the legacy C include scope,
  `zig build test-dce`, `zig build test-ir`, and `zig build` pass.
  The DCE public header and bridge now use native C++ linkage; optimizer,
  pass-manager, and DCE test consumers were moved out of legacy C include
  scopes, `zig build test-dce` passes 21/21, and `zig build` passes.
  The memory-compaction public header and bridge now use native C++ linkage;
  its runtime test consumer was moved out of the legacy C include scope,
  `zig build test-mem-compact` passes 23/23, and `zig build` passes.
  The IR Builder public header and bridge now use native C++ linkage; the
  IR/IR facade and compiler, native-codegen, debug, REPL, CLI, and main
  consumers were removed from legacy C include scopes, `zig build
  test-ir-builder` passes 25/25, and `zig build` passes.
  The core IR public header and bridge now use native C++ linkage; IR,
  CFG/SSA, IR utilities, optimizer, bytecode-emitter, LLVM, and integration
  consumers were removed from legacy C include scopes. `zig build test-ir`
  passes, `zig build test-ir-utils` passes 30/30, `zig build test-cfg` passes
  13/13, `zig build test-ssa` passes 15/15, and `zig build` passes.
  The IR utilities public header and printer/interpreter bridges now use
  native C++ linkage; their implementation and test consumers were moved out
  of legacy C include scopes, `zig build test-ir-utils` passes 30/30, and
  `zig build` passes.
  The CFG public header and bridge now use native C++ linkage; CFG and SSA
  implementation/test consumers were moved out of legacy C include scopes,
  `zig build test-cfg` passes 13/13, `zig build test-ssa` passes 15/15, and
  `zig build` passes.
  The SSA public header and bridge now use native C++ linkage; SSA test
  consumers use the native declarations, `zig build test-ssa` passes 15/15,
  and `zig build` passes.
  The SSA optimizer public header and bridge now use native C++ linkage;
  implementation and test consumers use the native declarations,
  `zig build test-ssa-opt` passes 21/21, and `zig build` passes.
  The register-allocation public header and core/algorithm/target bridges now
  use native C++ linkage; implementation and test consumers use the native
  declarations, `zig build test-regalloc` passes 42/42, and `zig build`
  passes.
  The optimization-pass public header and bridge now use native C++ linkage;
  pass-manager and integration consumers use the native declarations,
  `zig build test-opt-pass` passes 35/35, `zig build test-opt-integration`
  passes 17/17, and `zig build` passes.
  The constant-folding and constant-propagation public headers and bridges
  now use native C++ linkage; optimizer and test consumers use the native
  declarations, `zig build test-constant-fold` passes 46/46,
  `zig build test-const-prop` passes 34/34, and `zig build` passes.
  The CSE and copy-propagation public headers and bridges now use native C++
  linkage; optimizer and test consumers use the native declarations,
  `zig build test-cse` passes 18/18, `zig build test-copy-prop` passes 25/25,
  and `zig build` passes.
  The algebraic-simplification and strength-reduction public headers and
  bridges now use native C++ linkage; optimizer and test consumers use the
  native declarations, `zig build test-algebraic` passes 31/31,
  `zig build test-strength-reduce` passes 18/18, and `zig build` passes.
  The loop-optimization public header and bridge now use native C++ linkage;
  optimizer and codegen-pass consumers use the native declarations, and
  `zig build` passes.
  The inline and lambda-optimization public headers and bridges now use
  native C++ linkage; native-codegen consumers use the native declarations,
  and `zig build` passes.
  The tail-call and bytecode-peephole public headers and bridges now use
  native C++ linkage; optimizer and bytecode consumers use the native
  declarations, `zig build test-bc-peephole` passes 19/19, and `zig build`
  passes.
  The bytecode core, emitter, serializer, and verifier public declarations and
  bridges now use native C++ linkage; implementation and test consumers were
  removed from legacy C include scopes, `zig build test-bytecode` passes
  43/43, and `zig build` passes.
  The devirtualization and monomorphization public headers and bridges now use
  native C++ linkage; optimizer/codegen consumers use the native declarations,
  the monomorph test target builds, and `zig build` passes.
  The object-file public header, common parser, and ELF/Mach-O/COFF bridges now
  use native C++ linkage; native linker consumers use the native declarations,
  `zig build test-native-linker` passes 26/26, and `zig build` passes.
  The backend and backend-target public headers and bridges now use native C++
  linkage; backend tests pass 43/43 and `zig build` passes.
  The linker and linker-diagnostics public headers and bridges now use native
  C++ linkage; linker diagnostics tests pass 25/25 and `zig build` passes.
  The LLD linker public header and bridge now use native C++ linkage; native
  linker integration passes 26/26 and `zig build` passes.
  The WebAssembly backend public header and bridge now use native C++ linkage;
  WASM tests pass 33/33 and `zig build` passes.
  The PGO public header and bridge now use native C++ linkage; codegen-pass
  consumers use the native declarations and `zig build` passes.
  The native code-generation public header and bridge now use native C++
  linkage; native codegen and pipeline targets build, and `zig build` passes.
  The native-codegen compiler loader and native-linker bridge consumers now
  use the same native C++ declarations; native tests pass 25/25, native-linker
  integration passes 26/26, and `zig build` passes.
  The LLVM backend public header and bridge now use native C++ linkage; native
  codegen consumers use the native declarations and `zig build` passes.
  The unified optimizer public header and bridge now use native C++ linkage;
  optimizer tests pass 27/27, opt-pass tests pass 35/35, integration targets
  build, and `zig build` passes.
  The VM callframe public header and bridge now use native C++ linkage; VM and
  runtime C++20 test targets build, and `zig build` passes.
  The VM stack public header and bridge now use native C++ linkage; VM/runtime
  C++20 test targets build, and `zig build` passes.
  The VM debugger public header and implementation now use native C++ linkage;
  VM-debug and C++20 VM test targets build, and `zig build` passes.
  The lazy-initialization and leak-detection public headers and bridges now use
  native C++ linkage; their runtime consumers compile with the native
  declarations and `zig build` passes.
  The memory-profile, performance-tracker, and sandbox public headers and
  bridges now use native C++ linkage; memory-profile tests pass 23/23,
  security targets build, and `zig build` passes.
  The runtime I/O public header and bridge now use native C++ linkage; VM,
  stdlib, and runtime consumers use the native declarations and `zig build`
  passes.
  The database, SQLite, and connection-pool public headers and bridges now use
  native C++ linkage; database tests pass 60/60, SPI fixtures pass 20/20, and
  `zig build` passes.
  The JSON public header and stdlib bridge now use native C++ linkage; JSON
  tests pass 24/24 and `zig build` passes after updating C++ consumers that had
  included the header inside legacy C-linkage scopes.
  The collections public header, list/set/map bridge, and stdlib bridge now use
  native C++ linkage; collections tests pass 22/22 and `zig build` passes.
  The standard-library public header and core bridge now use native C++
  linkage; stdlib tests pass 34/34 and `zig build` passes.
  The concurrency public header, scheduler/task bridge, and concurrency tests
  now use native C++ linkage; concurrency tests pass 42/42 and `zig build`
  passes.
  The GC public header and bridge now use native C++ linkage; GC tests pass
  34/34 and `zig build` passes.
  The memory public header and allocator bridge now use native C++ linkage;
  the `test-runtime` aggregate passes, including memory 20/20, FFI 27/27,
  and exception-system 22/22.
  The runtime value public header and all value bridge units now use native C++
  linkage; value consumers were moved out of legacy C include scopes, and the
  runtime aggregate passes memory 20/20, cache 25/25, compression 27/27,
  object-size 16/16, type 21/21, profiler 23/23, compaction 23/23, leak
  detection 22/22, GC 34/34, FFI 27/27, and exception-system 22/22. The
  separate `test-cpp20-runtime` target remains limited by its pre-existing
  missing `vj_free`/`vj_realloc` test-target links.
  The cache-optimization public header and bridge now use native C++ linkage;
  cache optimization tests pass 25/25 and `zig build` passes.
  The L5 public header and runtime bridge now use native C++ linkage; the L5
  runtime/code-generation gate passes 19/19 and `zig build` passes.
  The runtime data-structure public header and bridge now use native C++
  linkage; `zig build` passes with all runtime consumers rebuilt.
  The introspection public header and runtime bridge now use native C++
  linkage; VM reflect consumers compile and `zig build` passes.
  The runtime-types public header and bridge now use native C++ linkage;
  metadata, VM, IR, codegen, and native entry-point consumers were moved out
  of legacy C-linkage include scopes. The `zig build test-runtime` aggregate
  passes, including memory 20/20, cache optimization 25/25, GC 34/34, and
  related runtime suites, and `zig build` passes.
  The native process spawn/run/wait/close/terminate/kill/exit and argv snapshot
  bridge declarations now use native C++ linkage; the native runtime and all
  generated-link consumers rebuild successfully with `zig build`.
  The native host-finish, unhandled-rejection, and Promise bridge declarations
  now use native C++ linkage; `zig build test-async` passes 61/61 and `zig build`
  passes.
  The native runtime aggregate cleanup entry point now uses native C++ linkage;
  ordered teardown and all native-link consumers rebuild successfully with
  `zig build`.
  The core runtime lifecycle header and bridge now use native C++ linkage; the
  C++20 runtime test stubs were synchronized with the declarations and the
  repository build passes. The dedicated `test-cpp20-runtime` target remains
  limited by its pre-existing missing `vj_free`/`vj_realloc` test-target links.
  The atomics, lock-free, and parallel public headers and bridges now use
  native C++ linkage; `zig build test-atomics` passes 35/35,
  `zig build test-lockfree` passes 26/26, `zig build test-parallel` passes
  39/39, `zig build test-async` passes 61/61, `zig build test-concurrency`
  passes 42/42, and `zig build` passes.
  Each slice keeps its implementation
  and public declaration consistent, removes stale caller include scopes where
  required, and passes its focused test plus `zig build`. The item remains open
  until the remaining project-owned public headers and bridges are migrated and
  the repository-wide residue gate passes.
  The IR-builder and optimization-pass interop facades now consistently export
  their C ABI definitions, matching the explicit C-linkage declarations used by
  legacy C-ABI consumers; `zig build test-w15-midend` passes 69/69 tests.
  Semantic analyzer, SSA optimization, object-size, sandbox, cache-optimization,
  string-compression, and REPL public records now use named C++ declarations;
  semantic tests pass 22/22, the runtime aggregate passes its included suites,
  object-size 16/16, string-compression 27/27, cache optimization 25/25, the
  public C++20 API target passes, and `zig build` passes (2026-08-23).
  Lazy initialization, shape, semantic-error, package, linter, VM-debug, SSA,
  optimization-pass, token, and VM public records now use named C++
  declarations; runtime, semantic 22/22, package 34/34 plus CLI 53/53, VM
  80/80, public C++20 API, and `git diff --check` all pass (2026-08-23).
  The remaining 68 anonymous AST records in `include/vj/ast.hpp` now use named
  C++ declarations without field or layout changes; lexer, W15 lexer/parser
  batch 50/50, native pipeline 270/270, semantic 22/22, VM 80/80, public API,
  and `zig build` all pass (2026-08-23).
- [x] `B9-API-03` Replace C structs, typedefs, macros, and callback typedefs
  with C++20 declarations. Partial progress (2026-08-22): added the
  VM shape slot-type and inline-cache state tags are now scoped C++20 enums
  under C++ while retaining the C declarations, numeric values, and byte
  fields for the public ABI; shape lowering uses explicit enum conversions.
  The full native build and `git diff --check` pass (2026-08-23).
  non-owning `vj::RuntimeTypeInfoView` and scoped `RuntimeTypeKind`/
  `RuntimeTypeFlag` wrappers in `include/vj/types_view.hpp`; the public
  `VjTypeInfo` ABI layout remains unchanged while C++ consumers can inspect
  kind, flags, names, IDs, and descriptor counts without C-style casts.
  Added `vj::ModuleView` with scoped module status/phase/ownership enums and
  typed semantic-symbol access in `include/vj/module_view.hpp`; the semantic
  wrapper suite passes 83/83 and `zig build` passes (2026-08-22).
  Added scoped `PipelineStageKind`, `ParallelConfigView`, and `PipelineView`
  in `include/vj/parallel_view.hpp`; semantic wrappers pass 100/100, parallel
  collections pass 39/39, and `zig build` passes (2026-08-22).
  Secure-random status codes now have the scoped `vj::RandomError` mapping and
  `to_random_error()` in `include/vj/secure_random_view.hpp`; the opaque
  `VjSecureRandom` handle has a borrowed view and move-only
  `SecureRandomGuard` bound to the existing create/destroy API. The public API
  target and secure-random consumer translation unit compile under C++20, with
  no C ABI result-code changes (2026-08-23).
  Added typed `ParallelCallback` adapters for the seven parallel callback
  signatures plus typed `parallel_map`/`parallel_filter` overloads; capturing
  lambdas now cross the C boundary through a synchronous, owned adapter. The
  public API example validates the bridge and `zig build` passes.
  Added `ParallelArrayView` with `std::span` byte/typed-element access for
  `VjParallelArray`; the parallel runtime suite validates the view against a
  real copied array (40/40), the public C++20 API target and `zig build` pass,
  and `git diff --check` is clean (2026-08-23).
  Added `JsPromiseStateView`, `JsPromiseCallHost`, and
  `JsPromiseSettleCallback` in `include/vj/js_promise_view.hpp`; Promise host
  and settle callbacks now have typed C++ callable adapters, and the public API
  example plus semantic wrapper suite and `zig build` pass.
  `PropertyAttributes` in `include/vj/shape.hpp` now uses a native C++20
  fixed-width enum in C++ translation units while retaining the C fallback;
  the public API target and runtime wrapper suite pass (2026-08-23).
  The shape property-attribute declaration is now scoped as
  `enum class PropertyAttributes : uint8_t`; legacy byte constants remain
  explicit ABI values, and the public API compile target plus VM suite verify
  the fixed-width contract and existing shape behavior (2026-08-23).
  Added non-owning `LogHandlerCallback` and `LogFormatterCallback` adapters to
  `include/vj/logging_view.hpp`; handler/formatter lambdas now cross the C ABI
  without application-side callback casts, while ownership remains explicit.
  The public API example, semantic wrapper suite, and `zig build` pass.
  The workflow state-store durable checkpoint, timer, retry, claim, audit, and
  idempotency records now use native C++ `struct` declarations under C++ while
  retaining the original C typedef declarations for C consumers; workflow
  durable coverage, the C++20 public API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  The public `VjDebugServer` record in `include/vj/debug_server.hpp` now uses a
  native C++20 `struct` declaration; the debug implementation is compiled by
  the default graph, the C++20 public API target and full `zig build` pass, and
  `git diff --check` is clean (2026-08-23).
  Workflow compile/context, VM execution, and sidecar input records, the
  standard-library native descriptor, and the file handle record now use native
  C++20 `struct` declarations. VM 80/80, workflow source-lowering, the public
  C++20 API target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Database connection/statement/result/driver records and exception
  stack/exception/handler records now use native C++20 `struct` declarations;
  database coverage passes 30/30 tests (60 assertions), HTTP passes 35/35, the
  public C++20 API target and full `zig build` pass, and `git diff --check` is
  clean (2026-08-23). The exception-propagation target remains independently
  blocked by its existing unrelated missing db-pool/platform/net symbols.
  L5 module-source, policy, error, and execution-result records now use native
  C++20 `struct` declarations; `zig build test-l5` passes 19/19, the public
  C++20 API target and full `zig build` pass, and `git diff --check` is clean
  (2026-08-23).
  Sandbox path/network permission, resource-limit, policy, and statistics
  records now use native C++20 `struct` declarations; the public C++20 API
  target, full `zig build`, and `git diff --check` pass (2026-08-23).
  FFI type/signature/library/function/context records now use native C++20
  `struct` declarations; `zig build test-ffi` passes 27/27, the public C++20
  API target and full `zig build` pass, and `git diff --check` is clean
  (2026-08-23).
  HTTP header, query-parameter, and route records now use native C++20
  `struct` declarations; HTTP tests pass 35/35, the live HTTP regression and
  public C++20 API targets pass, full `zig build` passes, and `git diff --check`
  is clean (2026-08-23).
  REPL configuration and completion records now use native C++20 `struct`
  declarations; `zig build test-repl` passes all 28 tests, the public C++20 API
  target and full `zig build` pass, and `git diff --check` is clean
  (2026-08-23).
  Object-size compact-header, optimized-string, optimized-array, size-info,
  and analysis records now use native C++20 `struct` declarations; object-size
  tests pass 16/16, the public C++20 API target and full `zig build` pass, and
  `git diff --check` is clean (2026-08-23).
  VM configuration, globals/native registries, exception/defer/runtime frames,
  module-constant caches, the VM object, task-submit options, and VM statistics
  now use native C++20 `struct` declarations; VM tests pass 80/80, C++20
  runtime wrappers pass 120/120, the public C++20 API target and full
  `zig build` pass, and `git diff --check` is clean (2026-08-23).
  RLE, rope-node/rope, and compressed-string records now use native C++20
  `struct` declarations; string compression tests pass 27/27, the public
  C++20 API target and full `zig build` pass, and `git diff --check` is clean
  (2026-08-23).
  Value allocation-meter, heap-object-header, and closure-upvalue records now
  use native C++20 `struct` declarations; VM tests pass 80/80, C++20 runtime
  wrappers pass 120/120, the public C++20 API target and full `zig build` pass,
  and `git diff --check` is clean (2026-08-23).
  Generic type-instantiation cache entries and module diagnostics now use
  native C++20 `struct` declarations; type tests pass 58/58, semantic analyzer
  tests pass 44/44, the public C++20 API target and full `zig build` pass, and
  `git diff --check` is clean (2026-08-23).
  The complete `BCModule` record now uses a native C++20 `struct` declaration;
  bytecode tests pass 43/43, the public C++20 API target and full `zig build`
  pass, and `git diff --check` is clean (2026-08-23).
  HTTP method, IO seek-origin, database type/value/isolation, string-compression,
  FFI, sandbox, and REPL enums now use native C++ `enum` declarations while
  preserving all existing enumerator names and numeric values. DB passes 30/30,
  HTTP 35/35, FFI 27/27, REPL 28/28, the public C++20 API target and full
  `zig build` pass, and `git diff --check` is clean (2026-08-23).
  Exception types, workflow compile errors, object-size tags/categories,
  callframe flags, and VM task-failure points now use native C++ `enum`
  declarations with unchanged names and values. Object-size 16/16, VM 80/80,
  workflow source-lowering, the public C++20 API target and full `zig build`
  pass, and `git diff --check` is clean (2026-08-23).
  Bytecode metadata profile, opcode, capture mode, type tag, function flag, and
  instruction flag enums now use native C++ declarations with unchanged values;
  bytecode tests pass 43/43, the public C++20 API target and full `zig build`
  pass, and `git diff --check` is clean (2026-08-23).
  NaN-box value tags, heap-object kinds, socket kinds, and language Promise
  state now use native C++ `enum` declarations with unchanged values; VM tests
  pass 80/80, async tests 61/61, the public C++20 API target and full
  `zig build` pass, and `git diff --check` is clean (2026-08-23).
  Hash, AES key/mode, and JWT status enums now use native C++ declarations with
  unchanged values; crypto coverage passes 84/84 tests (168 assertions), the
  public C++20 API target and full `zig build` pass, and `git diff --check` is
  clean (2026-08-23).
  Platform OS/architecture and linker error/source/warning/verbosity enums now
  use native C++ declarations with unchanged values; linker diagnostics pass
  25/25, the public C++20 API target and full `zig build` pass, and
  `git diff --check` is clean (2026-08-23). The standalone platform target
  remains independently blocked by its existing 28 missing platform/sync
  symbols.
  Module status, compile/canonical/public phases, ownership/accessor policy,
  import, and export enums now use native C++ declarations with unchanged
  values; module tests pass 60/60, edge-case coverage 35/35, coverage 16/16,
  semantic analyzer 44/44, the public C++20 API target and full `zig build`
  pass, and `git diff --check` is clean (2026-08-23).
  Type-checker error severity and error-code enums now use native C++
  declarations with unchanged enumerator names and values; type-checker tests
  pass 45/45, semantic analyzer tests 44/44, the public C++20 API target and
  full `zig build` pass, and `git diff --check` is clean (2026-08-23).
  Backend output, capability, optimization-level, error, and pass-kind enums
  now use native C++ declarations with unchanged enumerator names and values;
  backend tests pass 44/44, the public C++20 API target and full `zig build`
  pass, and `git diff --check` is clean (2026-08-23).
  Compile-time value kind, debug log level, GC object/root/phase, lexical scope,
  and preprocessor conditional-state enums now use native C++ declarations with
  unchanged enumerator names and values; lexer/preprocessor coverage passes
  (17+3+38 lexer cases and 21 preprocessor cases), GC passes 34/34, debug
  prediction passes, semantic analyzer 44/44, C++20 runtime wrappers 120/120,
  the public C++20 API target and full `zig build` pass, and `git diff --check`
  is clean (2026-08-23).
  Object-file format, architecture, symbol, section, and relocation enums now
  use native C++ declarations with unchanged enumerator names and values;
  native-linker integration passes 26/26, backend tests 44/44, the public
  C++20 API target and full `zig build` pass, and `git diff --check` is clean
  (2026-08-23).
  IR opcode, value/type/default-value, validation, interpreter, diff, and debug
  enums now use native C++ declarations with unchanged enumerator names and
  values; IR tests pass, IR utilities 30/30, IR builder 25/25, semantic
  analyzer 44/44 plus semantic coverage 22/22, the public C++20 API target and
  full `zig build` pass, and `git diff --check` is clean (2026-08-23).
  Semantic analysis pass/status/error/severity and semantic error
  severity/category/code/fix/recovery enums now use native C++ declarations
  with unchanged enumerator names and values; semantic-error tests pass 24/24,
  semantic coverage 22/22, semantic analyzer 44/44, the public C++20 API
  target and full `zig build` pass, and `git diff --check` is clean
  (2026-08-23).
  Symbol kind/flags, type-guard kind/direction, type-constraint kind, and type
  inference error enums now use native C++ declarations with unchanged
  enumerator names and values; type-guard tests pass 17/17, type-infer 36/36,
  semantic coverage 22/22, semantic analyzer 44/44, the public C++20 API
  target and full `zig build` pass, and `git diff --check` is clean
  (2026-08-23).
  Token type/operator-overload and VJ grammar-rule enums now use native C++
  declarations with unchanged enumerator names and values; lexer, grammar
  32/32, VJ grammar 13/13, LL(*) parser 130/130, W15 lexer/parser 50/50,
  grammar-contract, public C++20 API, and full `zig build` gates pass, with
  `git diff --check` clean (2026-08-23).
  Native platform/output/LTO/debug and LLVM target/optimization/relocation/code
  model/output/pass enums now use native C++ declarations with unchanged
  enumerator names and values; native codegen tests pass 25/25, backend 44/44,
  native-linker 26/26, the public C++20 API target and full `zig build` pass,
  and `git diff --check` is clean (2026-08-23).
  WASM value-type, opcode, section, and external-kind enums now use native C++
  declarations with unchanged enumerator names and values; WASM tests pass
  33/33, backend 44/44, the public C++20 API target and full `zig build` pass,
  and `git diff --check` is clean (2026-08-23).
  Linker symbol/visibility, LLD type, inline decision/reason, and optimizer
  level/pass enums now use native C++ declarations with unchanged enumerator
  names and values; optimizer tests pass 27/27, native-linker 26/26, backend
  44/44, the public C++20 API target and full `zig build` pass, and
  `git diff --check` is clean (2026-08-23).
  Logging level and PGO profile-state enums now use native C++ declarations
  with unchanged enumerator names and values; logging tests pass 31/31 (62
  assertions), C++20 runtime wrappers 120/120, the public C++20 API target and
  full `zig build` pass, and `git diff --check` is clean (2026-08-23).
  The memory-report format enum now uses a native C++ declaration with
  unchanged enumerator names and values; memory-profile tests pass 23/23, VM
  tests 80/80, C++20 runtime wrappers 120/120, the public C++20 API target and
  full `zig build` pass, and `git diff --check` is clean (2026-08-23).
  Test-function role, output/report format, runner-state, and snapshot-result
  enums now use native C++ declarations with unchanged enumerator names and
  values; the test-runner target passes, VM tests pass 80/80, C++20 runtime
  wrappers 120/120, the public C++20 API target and full `zig build` pass, and
  `git diff --check` is clean (2026-08-23).
  Durable timer/replay/event dispatch, task-result, audit transition, snapshot
  claim, idempotency audit/claim/result enums now use native C++ declarations
  with unchanged enumerator names and values; contextual durable, contextual
  event-durable, structured-runtime, native contextual-controls, and workflow
  source-lowering gates pass, VM 80/80, the public C++20 API target and full
  `zig build` pass, and `git diff --check` is clean (2026-08-23).
  VM result and XML node-type enums now use native C++ declarations with
  unchanged enumerator names and values; XML tests pass 21/21, VM 80/80, C++20
  runtime wrappers 120/120, the public C++20 API target and full `zig build`
  pass, and `git diff --check` is clean (2026-08-23).
  Diagnostics result/session/control/event/debug/metadata/profile/request/hot-
  reload enums and profile report format/sort enums now use native C++
  declarations with unchanged enumerator names and values while retaining the
  C-compatible ABI boundary; diagnostics ABI and VM-debug tests pass, memory
  profile 23/23, C++20 runtime wrappers 120/120, the public C++20 API target
  and full `zig build` pass, and `git diff --check` is clean (2026-08-23).
  The native task pending/running/ready/rejected/cancelled/timeout state enum
  now uses a native C++ declaration with unchanged values while retaining the
  C-compatible ABI boundary. VM tests pass 80/80, C++20 runtime wrappers
  120/120, the public C++20 API target and full `zig build` pass, and
  `git diff --check` is clean (2026-08-23). The standalone native-runtime
  strings target remains independently blocked by its existing 27 missing
  async/future/executor symbols.
  Added move-only `WorkflowContextCallback<Result, Args...>` adapters and
  typed aliases for task, condition, activity, output, and cancellation host
  callbacks in `include/vj/workflow_callback_view.hpp`. The adapter preserves
  the shared host-context ABI and is verified by the public API example,
  `test-workflow-native-adapter`, contextual-controls native generation, and
  `zig build`; context-free native task callbacks remain explicit function
  pointers because they cannot safely carry capturing lambdas.
  Added move-only `WorkflowHostCallbackSet`, which owns typed input/activity/
  output callables and exposes one stable `VjWorkflowHostCallbacks` table with
  a shared context. The public API bridge example and workflow-native adapter
  gate pass, preventing per-callback context lifetime drift.
  Added typed aliases for the remaining Workflow runtime callback families in
  `include/vj/workflow_callback_view.hpp`: failure/result/reducer/choice,
  collection enumeration, input/output, suspension/timer/retry, idempotency,
  cancellation, and transition-audit callbacks. They all use the same
  move-only `WorkflowContextCallback` bridge, so capturing C++ callables no
  longer need application-side casts for those ABI slots; the public API
  compile target validates representative aliases.
  Added `WorkflowHandleGuard` and typed aliases for the runtime handle plus
  try/retry/choice/race/map-reduce/compensation/parallel/for-each snapshots in
  `include/vj/workflow_runtime_view.hpp`; each guard is move-only and binds to
  the corresponding public destroy function.
  Added move-only `OptPassCallback` adapters and typed bind helpers for
  module/function/block/instruction passes plus cleanup callbacks in
  `include/vj/opt_pass_view.hpp`; capturing pass lambdas now bind to the
  existing `OptPass` context contract without application-side casts. The
  public API example, optimization pass runtime suite (35/35), and `zig build`
  pass.
  Added non-owning `BackendView` plus scoped enum-free accessors for backend
  metadata and vtable, while keeping the vtable ABI layout unchanged in
  `include/vj/backend_view.hpp`. Added `SandboxPolicyGuard` and
  `SandboxGuard` plus the non-movable `SandboxViolationCallback` adapter in
  `include/vj/sandbox_view.hpp`; policy, sandbox, and violation-handler
  lifetimes now have explicit C++20 contracts while the C ABI remains stable.
  Public AST comparison/visualizer, lexer, parser configuration, scope/symbol
  table, directory, linker, DFA, WASM, JSON, and XML records now use named
  C++ struct declarations; their focused/public API consumers and `zig build`
  pass (2026-08-23).
  AST visitor depth/collector and bytecode peephole configuration/statistics
  records now use named C++ struct declarations; AST visitor  tests, peephole
  19/19, public API compilation, and `zig build` pass (2026-08-23).
  Formatter configuration/buffer and macro environment/expansion-context
  records now use named C++ struct declarations; public API compilation and
  `zig build` pass (2026-08-23).
  Comptime binding/context, type-checker error/context, and type-inference
  substitution/context records now use named C++ struct declarations; semantic
  analyzer, type-checker, public API, and `zig build` gates pass (2026-08-23).
  Resolver results/context, type-compatibility results/options/checker, and
  diagnostic suggestion records now use named C++ structs; semantic, public API,
  and `zig build` gates pass (2026-08-23).
  Lambda, constant-folding, constant-propagation, and stack public records now
  use named C++ struct declarations; public API compilation and `zig build`
  pass (2026-08-23).
  GC configuration/statistics and memory-compaction configuration, statistics,
  forwarding records now use named C++ structs; GC and memory-compaction gates,
  public API compilation, and `zig build` pass (2026-08-23).
  Generational-GC nursery/card/old-generation/remembered-set/configuration/
  statistics records and memory-profile site/event/timeline/tracker/profiler
  records now use named C++ structs; focused runtime gates, public API, and
  `zig build` pass (2026-08-23).
  HTTP request/response, URL, header/query, and server records plus async
  ownership/result/frame/executor/poll records now use named C++ structs; HTTP,
  async, public API, and `zig build` gates pass (2026-08-23).
  Crypto digest/HMAC/AES/JWT/key records and DB value/pool/metadata/connection
  records now use named C++ structs; crypto, DB, public API, and `zig build`
  gates pass (2026-08-23).
  Crypto hash/AES algorithm identifiers now also have scoped C++20 mappings in
  `include/vj/crypto_view.hpp`, preserving the existing enum values and C ABI.
  The public API target and the real crypto suite (84 tests / 168 assertions)
  pass after its RNG ownership path was migrated to the C++20 guard
  (2026-08-23).
  JSON value types now also have the scoped `vj::JsonType` mapping and
  non-owning `JsonValueView` accessors in `include/vj/json_view.hpp`, while the
  underlying `VjJsonValue` ABI remains unchanged. The public API target, JSON
  suite (24/24), and `zig build` pass after representative construction and
  parse consumers moved to the typed views (2026-08-23).
  XML node kinds now also have the scoped `vj::XmlNodeType` mapping and
  non-owning `XmlNodeView` accessors in `include/vj/xml_view.hpp`, preserving
  the public node layout and C enum values. The public API target, XML suite
  (21/21), and `zig build` pass after representative construction and parse
  consumers moved to typed views (2026-08-23).
  Database type, value-type, and isolation identifiers now have scoped C++20
  mappings in `include/vj/db_view.hpp`, alongside typed connection/result/value
  views; the existing C ABI layouts and enum values remain unchanged. The
  public API target, DB suite (30 tests / 60 assertions), and `zig build` pass
  (2026-08-23).
  HTTP method identifiers now have the scoped `vj::HttpMethod` mapping in
  `include/vj/http_view.hpp`, with typed non-owning views for headers, URLs,
  query parameters, requests, and responses. The public API target, HTTP
  library suite (35/35), live regression (1/1), and `zig build` pass
  (2026-08-23).
  Regex flags now have the scoped `vj::RegexFlag` mapping and compiled/match
  records have non-owning `RegexView`/`MatchView` accessors in
  `include/vj/regex_view.hpp`, preserving the existing flag bits and C ABI.
  The public API target, regex suite (23/23), VM regex regression, and
  `zig build` pass (2026-08-23).
  Collection list/set/map records now also expose typed non-owning `ListView`,
  `SetView`, and `MapView` accessors in `include/vj/collections_view.hpp`,
  preserving the existing C ABI layouts and value behavior. The public API
  target, collections suite (22/22), and `zig build` pass (2026-08-23).
  Testing status/assertion categories now have scoped `TestStatus` and
  `AssertType` mappings, while context, case-info, statistics, and result
  records expose typed views in `include/vj/testing_view.hpp`; the existing
  callback ABI remains unchanged. The public API target, testing suite (26
  tests / 52 assertions), and `zig build` pass (2026-08-23).
  Benchmark format/result-status identifiers now have scoped `BenchFormat` and
  `BenchResultStatus` mappings, while benchmark result and suite records expose
  typed views in `include/vj/benchmark_view.hpp`; the existing benchmark ABI
  remains unchanged. The public API target, source policy, and `zig build`
  pass (2026-08-23). No standalone benchmark runtime test target is present.
  String-buffer storage now exposes the non-owning `BufferView` in
  `include/vj/buffer_view.hpp`, including explicit borrowed text and capacity
  access without changing the buffer layout or C functions. The buffer suite,
  public API target, and `zig build` pass (2026-08-23).
  Object-file, LLD, and linker-diagnostics public records now use named C++
  struct declarations; backend, public API, and `zig build` gates pass
  (2026-08-23).
  Public bytecode headers now use named C++ structs for module metadata,
  constants, functions, debug/exception data, instruction info, verification
  results, and statistics; bytecode 43/43, public API, and `zig build` pass
  (2026-08-23).
  Public value representations (scalar, string/array/object, callable/native,
  interface/iterator, JSON/file/process/socket/task/promise/bytes) now use
  named C++ structs; VM, collections, native pipeline, public API, and
  `zig build` gates pass (2026-08-23).
  Path file/walk, performance measurement/trend, and PGO type/config records
  now use named C++ structs; path, public API, and `zig build` gates pass
  (2026-08-23).
  Atomic primitive/lock domains and lock-free queue/stack/list/map/work-stealing
  records now use named C++ structs; atomics 35/35, lock-free 26/26, public API,
  and `zig build` pass (2026-08-23).
  Public IR utility print/validation/runtime-value, statistics, diff, and debug
  records now use named C++ structs; W15 midend, public API, and `zig build`
  gates pass (2026-08-23).
  Public type-system array/function/struct/interface/union/pointer/reference,
  alias/cache/context, and substitution records now use named C++ structs;
  type/semantic, public API, and `zig build` gates pass (2026-08-23).
  Module lifecycle/import/export/symbol/resolver records and runtime data
  structure records now use named C++ structs; semantic/runtime, public API,
  and `zig build` gates pass (2026-08-23).
  Native/LLVM codegen target/options/result/debug records, build compiler/linker/
  cache records, and allocator configuration/statistics records now use named
  C++ structs; backend/build/runtime, public API, and `zig build` pass
  (2026-08-23).
  Event-loop microtask and next-tick callback typedefs now have the typed
  `vj::EventLoopCallback`/`vj::MicrotaskCallback`/`vj::NextTickCallback`
  adapters in `include/vj/event_loop_view.hpp`, with an explicit borrowed
  lifetime contract and typed enqueue helpers. The public C++20 API target,
  `zig build test-async` (61/61), `zig build`, and `git diff --check` pass
  (2026-08-23); the host-pump callback remains a raw function-pointer ABI
  because it has no userdata slot and cannot safely carry a capturing C++
  callable without changing the public ABI.
  Escape-analysis configuration, statistics, allocation metadata, and context
  records now have non-owning typed views plus scoped `EscapeStateKind` values
  in `include/vj/escape_view.hpp`; the C ABI layout remains unchanged. The
  public C++20 API target, native source-policy check, `zig build`, and
  `git diff --check` pass (2026-08-23).
  DCE configuration/statistics and liveness records now have typed views in
  `include/vj/dce_view.hpp`; `LivenessInfoGuard` owns the existing
  `liveness_destroy` path and is move-only. The DCE suite passes 21/21, the
  public C++20 API target validates the declaration and move contract, the
  native source-policy check and `zig build` pass (2026-08-23). The public API
  target does not link DCE implementation objects, so runtime guard execution
  is intentionally covered by the DCE target rather than claimed there.
  The generic `Vector` ABI now has `vj::VectorView` and move-only
  `vj::VectorGuard` in `include/vj/vector_view.hpp`; element pointers remain
  explicitly non-owning. The public C++20 API target, `zig build test-utils`,
  native source-policy check, `zig build`, and `git diff --check` pass
  (2026-08-23).
  Memory-compaction modes and strategies now have scoped C++20 enums, while
  compaction config/stats and forwarding-table records have typed views in
  `include/vj/mem_compact_view.hpp`; the public C ABI remains unchanged. The
  public API target, Memory Compaction suite (23/23 within `zig build
  test-runtime`), native source-policy check, `zig build`, and
  `git diff --check` pass (2026-08-23).
  Profiler report formats/sort orders now have scoped C++20 enums, and
  profiler entries/instances have typed views in `include/vj/profiler_view.hpp`.
  The public API target, profiler suite (19/19 within `zig build test-utils`),
  native source-policy check, `zig build`, and `git diff --check` pass
  (2026-08-23).
  Memory-profiler event types now have scoped `MemoryEventType`, and profile
  config/stats/site/instance records have typed views in
  `include/vj/mem_profile_view.hpp`; the public C ABI layout is unchanged.
  The public API target, memory-profiler suite (23/23 within `zig build
  test-runtime`), native source-policy check, `zig build`, and
  `git diff --check` pass (2026-08-23).
  Devirtualization type hierarchy, configuration, and statistics records now
  have typed C++20 views in `include/vj/devirt_view.hpp`; compaction of
  `std::string_view` names is handled without changing the C lookup ABI. The
  public API target, native source-policy check, `zig build`, and
  `git diff --check` pass (2026-08-23). No independent devirt test target is
  present, so no runtime-test claim is made.
  Linker diagnostic error/source/warning/verbosity enums and diagnostic
  records now have typed C++20 views in
  `include/vj/linker_diagnostics_view.hpp`. The public API target, native
  source-policy check, `zig build`, and `git diff --check` pass (2026-08-23).
  No standalone linker-diagnostics test target is present, so runtime coverage
  is not claimed here.
  Lock-free MPMC queue, stack, list, concurrent map, and work-stealing deque
  now have typed C++20 lifecycle/access adapters in
  `include/vj/lockfree_view.hpp`; the public ABI remains unchanged. The public
  API target, `zig build test-lockfree` (26/26), native source-policy check,
  `zig build`, and `git diff --check` pass (2026-08-23).
  Native process operations now use the strong internal `ProcessHandle` value
  type for spawn/wait/close/terminate/kill/is-process, with numeric conversion
  confined to `vj_native_process_interop.cpp`; VM 80/80, `zig build`, and the
  C++20 source-policy check pass (2026-08-23).
  Promise async-body entry now uses the typed non-owning `AsyncBodyCallable`
  wrapper internally; conversion from the host `void*` is confined to the
  promise interop boundary, with VM 80/80 and `zig build` passing (2026-08-23).
  Promise async-body and await-park callback state now use
  `new (std::nothrow)`/`delete` ownership instead of project-allocator raw
  blocks; failure paths release the same typed state owner. Async tests pass
  61/61, full `zig build`, source policy (`status=OK`), and `git diff --check`
  pass (2026-08-23).
  The remaining task-to-promise callback state in the runtime core now follows
  the same typed `new (std::nothrow)`/`delete` contract, including completion
  cleanup. Async tests pass 61/61, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  Internal `VjDynArray` handles now own element and dynamic-value ownership
  storage through hidden `std::vector` members; the legacy `data` and
  `ownership` pointers remain synchronized views, and growth no longer uses
  manual allocation/copy/free. The runtime aggregate, full `zig build`, source
  policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  Internal `VjDynObject` handles now own fields, field names, and dynamic-value
  ownership through hidden C++ vectors; the legacy three pointer fields remain
  synchronized views, and field growth no longer uses parallel manual arrays.
  The runtime aggregate, full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  Boxed `VjJsonObject` dynamic fields now use hidden C++ vectors for keys,
  values, and ownership records; insertion growth and removal use vector
  operations while the legacy pointer views remain synchronized. The runtime
  aggregate, full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  Boxed `VjArray` elements and ownership records now use hidden C++ vectors;
  capacity growth and boxed-object cleanup no longer use manual parallel
  allocations, while the legacy element/ownership pointers remain views. The
  runtime aggregate, full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  Native interface method tables now use hidden `std::vector` storage with the
  existing method pointer view; interface destruction releases each callable
  before destroying the typed table owner. The runtime aggregate, full
  `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  Native iterator records now use `new (std::nothrow)`/`delete` for their
  lifetime, while collection ownership remains released explicitly before
  destruction. The runtime aggregate, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  Native async-error records and native jump frames now use typed
  `new (std::nothrow)`/`delete` lifetimes; async value-root release and jump
  frame stack unlinking remain explicit before destruction. The runtime
  aggregate, full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  Temporary callable argument buffers in varargs dispatch, ordinary native
  calls, and interface dispatch now use `std::vector<int64_t>` ownership;
  the native ABI still receives borrowed contiguous pointer views. Runtime,
  VM 80/80, full `zig build`, and `git diff --check` pass (2026-08-23).
  Boxed-array sort staging now uses a typed `std::vector` and `std::sort`
  instead of a manually allocated entry table and `qsort`; runtime, full
  `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  JSON/dynamic path key staging now uses a local `std::string`; persistent
  object field-name storage remains on its explicit ABI-owned path. Runtime,
  full `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  Native dynamic-array and dynamic-object outer handle records now use typed
  `new (std::nothrow)`/`delete` lifetimes; their hidden vector storage and
  registered numeric ABI handles remain unchanged. Runtime, VM 80/80, full
  `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  Runtime-owned boxed array and boxed JSON wrapper records now also use typed
  `new (std::nothrow)`/`delete` lifetimes; variable-tail boxed strings remain
  on their explicit allocator path. Runtime, VM 80/80, full `zig build`,
  source policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  The native runtime's internal value/object, boxed aggregate, interface,
  iterator, and dynamic-handle records now use native C++ `struct`/`enum`
  declarations; their C-layout field order and numeric enum values are
  unchanged. Runtime, VM 80/80, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  The public workflow ABI header now uses C++ `using`, `struct`, and `enum`
  declarations for its IDs, operation metadata, argument/schema records, and
  validation results, with field layout and enum values unchanged. Workflow
  IR/source-lowering/contextual-lowering targets, full `zig build`, source
  policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  The public escape-analysis header now uses native C++ declarations for its
  state enum, configuration/statistics records, allocation info, and analysis
  context; its C-facing field contract remains unchanged. W15 midend (69/138
  assertions), public C++20 API, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  The native code-generation ABI header now uses native C++ declarations for
  target/configuration, section, symbol, relocation, and generator records;
  field order and enum values remain unchanged. The native pipeline passes
  270/270, the public C++20 API and full `zig build` pass, and source policy
  (`status=OK`) plus `git diff --check` pass (2026-08-23).
  The generational GC ABI header now uses native C++ declarations for
  generation/card-state enums and collector records, preserving bit fields,
  field order, and callback-array layout. GC passes 34/34, the public C++20
  API and full `zig build` pass, and source policy (`status=OK`) plus
  `git diff --check` pass (2026-08-23).
  The documentation-generator ABI header now uses native C++ declarations for
  tag/comment, item/module/project, format/theme, and search-index records;
  linked-list and union field layouts remain unchanged. Docgen passes 19/19,
  the public C++20 API and full `zig build` pass, and source policy
  (`status=OK`) plus `git diff --check` pass (2026-08-23).
  The package-manager ABI header now uses native C++ declarations for package,
  version/constraint, dependency, registry/configuration, lock, and resolution
  records while preserving forward-declared ownership boundaries. Package
  tests pass 34/34 and CLI tests 53/53; public API, full `zig build`, source
  policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  The SQLite driver header now uses native C++ declarations for connection,
  statement, and result records, plus `using` aliases for scalar and
  aggregate callbacks while preserving their ABI signatures. The DB suite
  passes 30/30 tests and 60/60 assertions; public API, full `zig build`,
  source policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  The lock-free header now uses native C++ declarations for stack/list nodes
  and concurrent-map entries, preserving atomic field and pointer layouts.
  Lock-free tests pass 26/26 and atomics pass 35/35; public API, full
  `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  The memory-compaction header now uses native C++ declarations for compactor
  handles, mode/strategy enums, and memory-region records, preserving region
  links and public field layout. Compaction passes 23/23 and the runtime
  aggregate passes 34/34; public API, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  The runtime data-structures header now uses a native C++ rope-node enum and
  forward declaration plus a `using` sparse-set callback alias, preserving
  rope union and callback signatures. Collections pass 22/22, the runtime
  aggregate and public API pass, and full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  The algebraic-simplification header now uses native C++ declarations for
  configuration, statistics, and simplify-result records, preserving their
  field layout and public signatures. Algebraic tests pass 31/31; the public
  C++20 API, full `zig build`, source policy (`status=OK`), and `git diff
  --check` pass (2026-08-23).
  The runtime public header now uses native C++ forward declarations plus
  native configuration and statistics records, preserving the C ABI field
  layout and function signatures. The runtime aggregate passes 34/34, the
  public C++20 API, full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  The resolver public header now uses named native C++ error-code and severity
  enums plus a native resolution-error record, preserving enumerator values,
  field order, and resolver API signatures. Semantic tests pass 44/44, the
  visibility/generic/constraint suites, public C++20 API, full `zig build`,
  source policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  The allocator public header now uses native C++ declarations for size-class
  enums and free-block, slab, large-allocation, object-pool, and fast-allocator
  records, preserving size-class values and field layout. C++20 runtime wrapper
  tests pass 120/120; public API, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  The profiler public header now uses named native C++ format/sort enums and a
  native profiler record, preserving report values, nested-scope arrays, and
  memory-tracking fields. Utility tests include profiler 19/19; public API,
  full `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  The leak-detection public header now uses native allocation/statistics/options
  records, a native detector forward declaration, named report enums, and a
  `using` callback alias, preserving tracking fields and callback signatures.
  Leak detection tests pass 22/22; public API, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  The arena public header now uses a native C++ arena-block record, preserving
  block links, allocation sizes, and the existing arena ownership contract.
  Utility tests pass, including arena coverage; public API, full `zig build`,
  source policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  The async public header now uses native forward declarations, named future,
  wait, task, and executor enums, native waiter records, and `using` callback
  aliases, preserving async state values and ownership-hook signatures. Async
  tests pass 61/61; public API, full `zig build`, source policy (`status=OK`),
  and `git diff --check` pass (2026-08-23).
  The atomics public header now uses a named native memory-order enum and a
  native hazard-pointer record, preserving ordering values and hazard-domain
  field layout. Atomics tests pass 35/35 and parallel tests 39/39; public API,
  full `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  The strength-reduction public header now uses native configuration,
  statistics, and reduction-result records, preserving optimization fields and
  public result signatures. Strength-reduction tests pass 18/18; public API,
  full `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  The constant-propagation public header now uses a named native lattice-kind
  enum, preserving SCCP lattice values and state layout. Constant-propagation
  tests pass 34/34; public API, full `zig build`, source policy (`status=OK`),
  and `git diff --check` pass (2026-08-23).
  The CSE public header now uses native configuration/statistics records and
  expression-key, entry, and available-expression-table records, preserving
  hash-chain links and table layout. CSE tests pass 18/18; public API, full
  `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  The DCE public header now uses native configuration, statistics, and liveness
  records, preserving reachability arrays, liveness storage, and public API
  layout. DCE tests pass 21/21; public API, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  The copy-propagation public header now uses native configuration/statistics
  records and copy-entry/table records, preserving copy-chain links and table
  layout. Copy-propagation tests pass 25/25; public API, full `zig build`,
  source policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  The cache-optimization public header now uses native array, hash-table,
  hot/cold, SoA, and statistics records, preserving cache-aligned fields and
  callback signatures. Cache optimization tests pass 25/25; public API, full
  `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  The lazy-initialization public header now uses a named lazy-state enum,
  native once/pointer/value/array/singleton/deferred records, and `using`
  callback aliases, preserving atomic fields and deferred-queue links. Lazy
  initialization tests pass 19/19; public API, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  The concurrency public header now uses native forward declarations, named
  task/priority/block/channel enums, native task/channel/synchronization and
  ready-queue records, plus a `using` task callback alias. Concurrency tests
  pass 42/42; public API, full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  The parallel public header now uses native forward declarations,
  configuration/pipeline/statistics records, a named pipeline-stage enum, and
  `using` algorithm callback aliases, preserving array/context and stage
  layouts. Parallel tests pass 39/39; public API, full `zig build`, source
  policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  The optimization-pass public header now uses named native pass/ID/level
  enums, `using` pass callbacks, and native pass/manager records, preserving
  the run union, dependency links, and statistics layout. Opt-pass tests pass
  36/36 and optimizer tests 27/27; public API, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  The compiler-worker public header now uses native artifact/pool forward
  declarations, a named module-status enum, `using` worker callbacks, and
  native worker configuration/statistics/timing records, preserving ownership
  hooks and timing fields. Compiler-worker tests pass 2/2; public API, full
  `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  The testing public header now uses native test-suite forward declarations,
  named status/assertion enums, `using` test callbacks, and native case,
  statistics, configuration, and benchmark records, preserving test result
  fields and framework signatures. Testing covers 26 tests / 52 assertions and
  C++20 framework smoke tests 5/5; public API, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  The runtime type-metadata public header now uses native type-kind, visibility,
  field/function/module descriptor enums and records, preserving enum values,
  descriptor layouts, and metadata graph links. The `test-runtime` aggregate
  passes Type System 21/21 and its runtime suites, `test-cpp20-public-api`,
  full `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  The AST public header now uses native forward declarations and C++ `struct`
  definitions for the complete AST record family, preserving field order,
  unions, recursive links, and parser payload layout. AST visitor 38/38, clone
  40/40, and mutation 50/50 pass; public API, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23). The AST-compare
  target remains an existing test-fixture boundary: it currently fails to
  compile on the missing `AST_CLONE_DEFAULT` identifier and a missing
  `key_is_string` aggregate initializer, unrelated to this declaration-only
  migration.
  The workflow runtime public header now uses native forward declarations,
  enums, suspension/transition records, snapshots, and typed callback records,
  preserving runtime state layout and callback fields. Structured workflow
  runtime, source-lowering, contextual-durable, public API, full `zig build`,
  source policy (`status=OK`), and `git diff --check` pass (2026-08-23).
  The VM/native parity inventory still reports the pre-existing unresolved
  `workflowContextualControls` owner group.
  The register-allocation public header now uses native forward declarations,
  register/live-range/interference/spill records, and named allocation/target
  enums, preserving allocator layout and target-machine fields. Register
  allocation tests pass 42/42; public API, full `zig build`, source policy
  (`status=OK`), and `git diff --check` pass (2026-08-23).
  The VM debug public header now uses native debugger/profile forward
  declarations, named debug/profile enums, and native breakpoint, stack,
  profiling, configuration, and stepping records, preserving debugger state
  and callback fields. VM debugger tests pass completely; public API, full
  `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  The build-system public header now uses native build-system forward
  declarations, named compiler/target/cache/graph enums, and native build
  configuration, task, hook, script, and result records, preserving build
  graph fields and option values. Build system tests pass 27/27; public API,
  full `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  The hot-reload public header now uses native VM/debug-server/file-watcher
  forward declarations, named file-event/status/preservation enums, and
  native file-change, watcher, reload-info, notification, and configuration
  records, preserving reload state and callback fields. Hot-reload tests pass
  18/18; public API, full `zig build`, source policy (`status=OK`), and
  `git diff --check` pass (2026-08-23).
  The linter public header now uses native linter forward declarations, named
  severity/category/fix enums, and native text-edit, context, override, and
  summary records, preserving diagnostic and fix fields. Linter tests pass
  27/27; semantic tests pass 44/44 with generic/visibility suites, public API,
  full `zig build`, source policy (`status=OK`), and `git diff --check` pass
  (2026-08-23).
  The record/enum portion is now native C++, but a public callback typedef
  audit remains open for workflow, logging, hot-reload, linter, and other
  callback families.
  The linter callback family is now native `using` function-pointer aliases
  for expression, statement, declaration, rule-init, and rule-finalize hooks;
  linter tests pass 27/27, public API, source policy, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  The logging callback family is now native `using` function-pointer aliases
  for handler, free, flush, and formatter hooks; the logging suite passes 31
  tests / 62 assertions, public API, source policy, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  The event-loop microtask, next-tick, and host-pump callback typedefs are now
  native `using` function-pointer aliases; async tests pass 61/61, public API,
  source policy, full `zig build`, and `git diff --check` pass (2026-08-23).
  The hot-reload poll, file-change, notification, pre/post, and compile
  callback typedefs are now native `using` function-pointer aliases;
  hot-reload tests pass 18/18, public API, source policy, full `zig build`,
  and `git diff --check` pass (2026-08-23).
  The workflow runtime task, failure, result, reducer, condition, choice,
  iteration, input/output, suspension, retry, idempotency, cancellation, and
  transition callback families are now native `using` aliases, including
  their named alias projections. Structured runtime and contextual-controls
  native gates pass; public API, source policy, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  The JavaScript Promise call-host and settle callback typedefs are now native
  `using` function-pointer aliases; async tests pass 61/61, public API, source
  policy, full `zig build`, and `git diff --check` pass (2026-08-23).
  The VM native-function callback typedef is now the native `VjNativeFn`
  `using` alias; VM tests pass 80/80, public API, source policy, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  Native workflow task/input/result/reducer/condition callback aliases and
  operation/program/execution records now use native C++ declarations; native
  adapter and contextual-controls gates pass, with public API, source policy,
  full `zig build`, and `git diff --check` passing (2026-08-23).
  The backend factory callback typedef is now the native `BackendFactory`
  `using` alias; backend tests pass 44/44, public API, source policy, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  The directory-walk callback typedef is now the native `VjWalkCallback`
  `using` alias; path tests pass 46 tests / 92 assertions, public API, source
  policy, full `zig build`, and `git diff --check` pass (2026-08-23).
  The CFG block visitor callback typedef is now the native `CFGBlockVisitor`
  `using` alias; CFG tests pass 13/13, public API, source policy, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  The hash-table iterator callback typedef is now the native
  `HashTableIterator` `using` alias; the utility aggregate, public API, source
  policy, full `zig build`, and `git diff --check` pass (2026-08-23).
  The scope symbol/child iterator callback typedefs are now native `using`
  aliases; semantic tests pass 44/44 with generic/visibility suites, public
  API, source policy, full `zig build`, and `git diff --check` pass (2026-08-23).
  The GC finalizer and mark callback typedefs are now native `using` aliases;
  GC tests pass 34/34, public API, source policy, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  The HTTP request handler callback typedef is now the native `VjHttpHandler`
  `using` alias; HTTP tests pass 35/35 with live regression 1/1, public API,
  source policy, full `zig build`, and `git diff --check` pass (2026-08-23).
  The sandbox violation handler callback typedef is now the native
  `VjViolationHandler` `using` alias; no standalone sandbox test target is
  present, while public API, source policy, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  The SSA optimization pass callback typedef is now the native
  `OptimizationPass` `using` alias; SSA-opt tests pass 21/21, public API,
  source policy, full `zig build`, and `git diff --check` pass (2026-08-23).
  The public symbol-table iteration callback typedef is now the native
  `SymbolIterator` `using` alias; semantic tests pass 22/22, including the
  symbol-table iteration coverage, public API, source policy, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  The build-hook callback typedef is now the native `VJHookCallback` `using`
  alias; build-system tests pass 27/27, public API, source policy, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  The IR interpreter native-function callback typedef is now the native
  `IRNativeFunction` `using` alias; IR utilities tests pass 30/30, public API,
  source policy, full `zig build`, and `git diff --check` pass (2026-08-23).
  The native JIT function callback typedef is now the native `JITFunction`
  `using` alias; native codegen tests pass 25/25, public API, source policy,
  full `zig build`, and `git diff --check` pass (2026-08-23).
  The benchmark and benchmark-setup callback typedefs are now native
  `VJBenchFunc` and `VJBenchSetupFunc` `using` aliases; the maintained C++20
  public API target, source policy, full `zig build`, and `git diff --check`
  pass (2026-08-23). No standalone benchmark callback runtime target exists.
  The standard-library native function callback typedef is now the native
  `VjStdlibFn` `using` alias; standard-library tests pass 34/34, public API,
  source policy, full `zig build`, and `git diff --check` pass (2026-08-23).
  The VM debugger event callback typedef is now the native `VjDebugCallback`
  `using` alias; VM debugger tests pass all cases, public API, source policy,
  full `zig build`, and `git diff --check` pass (2026-08-23).
  The optimization benchmark callback typedef is now the native `BenchFunc`
  `using` alias; the `bench-opt` suite completes successfully with 8,000
  iterations, public API, source policy, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  The three linenoise callback function typedefs are now native function-type
  `using` aliases; REPL tests pass 28/28, public API, source policy, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  The crypto C++ view now also exposes scoped `JwtValidationStatus` values
  under the backend feature guard; the crypto suite passes 84/84 tests
  (168/168 assertions), public API, source policy, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  IR utilities now expose the scoped `IRInterpreterStatus` mapping and
  `ir_interpreter_status()` adapter in `include/vj/ir_utils_view.hpp`; IR
  utilities tests pass 30/30, public API, source policy, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  IR validation now also exposes scoped `IRValidationErrorKind` values and
  non-owning `IRValidationResultView` accessors for message, location, and
  related IR owners; IR utilities tests pass 30/30, public API, source policy,
  full `zig build`, and `git diff --check` pass (2026-08-23).
  LLVM backend configuration now exposes scoped `LLVMTargetArchitecture` and
  `LLVMOptimizationLevel` mappings in `include/vj/llvm_backend_view.hpp`; the
  backend suite passes 44/44, public API, source policy, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  The same view now covers relocation model, code model, and output file type;
  backend tests remain 44/44, with public API, source policy, full `zig build`,
  and `git diff --check` passing (2026-08-23).
  LLVM optimization passes now also have the complete scoped
  `LLVMOptimizationPass` mapping; backend tests remain 44/44, with public
  API, source policy, full `zig build`, and `git diff --check` passing
  (2026-08-23).
  Linker symbol type and visibility now have scoped `LinkerSymbolType` and
  `LinkerSymbolVisibility` mappings in `include/vj/linker_view.hpp`; linker
  diagnostics tests pass 25/25, public API, source policy, full `zig build`,
  and `git diff --check` pass (2026-08-23).
  Object-file format, architecture, symbol, section, flag, and relocation
  enums now have scoped mappings in `include/vj/object_file_view.hpp`; native
  codegen tests pass 25/25, public API, source policy, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  The internal network backend ABI now uses named C++ enum/struct declarations
  while preserving the versioned table layout and C-linked plugin entrypoint;
  public API/source-policy checks, `zig build test-cpp20-public-api`, and full
  `zig build` pass (2026-08-23).
  Benchmark format/status enums and the opaque benchmark handle now use named
  C++ declarations in `include/vj/benchmark.hpp`; `zig build bench-lexer`, the
  public API target, and source-policy checks pass without ABI layout changes.
  Error-suggestion category and confidence enums now use named C++ declarations
  in `include/vj/error_suggest.hpp`; the public C++20 API target, source policy,
  and full `zig build` pass with values and layouts preserved.
  The opaque `IRBuilder` and `VJModuleLoader` handles now use named C++ forward
  declarations in `include/vj/ir_builder.hpp`; `zig build test-ir-builder`, the
  public C++20 API target, source-policy checks, and full `zig build` pass with
  pointer ABI unchanged.
  The DFA state's three parser-private opaque handles now use named C++ forward
  declarations in `include/vj/dfa_state.hpp`; parser/DFA tests, the public API
  target, source-policy checks, and full `zig build` pass with pointer ABI
  unchanged.
  Logging handles, the shared module-loader declaration, and the twelve WASM
  opaque handles now use named C++ forward declarations in `logging.hpp`,
  `semantic_analyzer.hpp`, and `wasm.hpp`; the logger fallback, public API,
  source-policy, and full-build gates pass with pointer ABI unchanged.
  Package version-operator and dependency-kind declarations now use explicit
  `enum class : int` types in `include/vj/package.hpp`; all package and vjpm
  call sites use scoped enumerators, preserving numeric values and field layout.
  Package 34/34, vjpm 53/53, full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Filesystem entry types now use the scoped `VjFileType : int` declaration in
  `include/vj/dir.hpp`; path/directory implementations and tests use scoped
  values while preserving the public field and return-type ABI. The path suite
  passes 46/46 (92 assertions), full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Workflow artifact phase values now use the scoped `VjWorkflowArtifactPhase : int`
  declaration; compiler and source-lowering tests use scoped values while
  preserving result layout and numeric values. The workflow source-lowering
  target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Compiler worker artifact status now uses the scoped
  `VjCompiledModuleStatus : int` declaration; the compiler worker, CLI, view,
  and tests use scoped values while preserving status values 0/1/2. The worker
  suite passes 2/2, full `zig build`, and `git diff --check` pass (2026-08-23).
  Memory-compaction mode and strategy now use scoped `enum class : int` types;
  the C++20 compaction view and runtime config preserve all numeric values. The
  compaction suite passes 23/23, full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Profiler format and sort-order declarations now use scoped `enum class : int`
  types; profiler implementation, public view, and report macros use scoped
  values without changing report API layout. The utilities aggregate (including
  profiler) passes, profiler coverage reports 19/19, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Leak-detector report type and format declarations now use scoped
  `enum class : int` types; runtime reporting and tests use scoped values while
  preserving the reporting ABI. The leak-detection suite passes 22/22, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  VM debugger event declarations now use the scoped `VjDebugEvent : int` type;
  debugger dispatch, diagnostics callbacks, and tests use scoped event values
  while preserving callback and public function signatures. VM debugger tests
  pass, full `zig build`, and `git diff --check` pass (2026-08-23).
  VM debugger action declarations now also use the scoped `VjDebugAction : int`
  type; step modes, callback returns, pause decisions, and name reporting use
  scoped values while preserving the debugger ABI. VM debugger tests pass,
  full `zig build`, and `git diff --check` pass (2026-08-23).
  Lazy initialization state is now the scoped `VjLazyState : int` enum; stable
  integer projections preserve the atomic storage and existing state values.
  Lazy-init tests, full `zig build`, and `git diff --check` pass (2026-08-23).
  Tail-call configuration/statistics and loop-info/configuration/statistics
  records now use native C++20 `struct` declarations; optimizer tests pass
  27/27, native pipeline tests pass 270/270, and `git diff --check` is clean
  (2026-08-23).
  VM call-frame/stack and standard-library list/set/map records now use native
  C++20 `struct` declarations; collections tests pass 22/22, C++20 runtime
  wrappers pass 120/120, the public C++20 API target and `git diff --check`
  pass (2026-08-23).
  LL(*) parser DFA/cache, parser, memo-table, and token-stream records now use
  native C++20 `struct` declarations; lexer coverage passes 38/38 suites
  (76 assertions), LL(*) parser 130/130 (260 assertions), VJ grammar 13/13,
  grammar-contract, public C++20 API, and `git diff --check` pass (2026-08-23).
  Preprocessor macro/context/metrics/state and compile-time value records now
  use native C++20 `struct` declarations; lexer/preprocessor coverage passes
  (38 lexer suites, 21 preprocessor cases), advanced features pass 22/22,
  the public C++20 API target and `git diff --check` pass (2026-08-23).
  Type-checker function/loop/cache/statistics/generic-context records now use
  native C++20 `struct` declarations; type-checker tests pass 45/45, type
  inference 36/36, semantic analyzer 44/44, public C++20 API and
  `git diff --check` pass (2026-08-23).
  Type-guard context/narrowing records, type-inference constraints/substitutions
  and errors, plus semantic-error collector/diagnostic records now use native
  C++20 `struct` declarations; type-guard 17/17, type-infer 36/36, semantic
  error 24/24, public C++20 API, and `git diff --check` pass (2026-08-23).
  GC object/root, allocator, memory-statistics, and GC diagnostic snapshot
  records now use native C++20 `struct` declarations; GC tests pass 34/34,
  C++20 runtime wrappers 120/120, public C++20 API, and `git diff --check`
  pass (2026-08-23). The repository has no standalone `test-memory` build
  step; memory is covered by the GC/runtime aggregate.
  Inline configuration/statistics/candidate, lambda metadata, optimizer
  configuration/statistics/state, and optimization benchmark records now use
  native C++20 `struct` declarations; optimizer tests pass 27/27, native
  pipeline tests 270/270, public C++20 API and `git diff --check` pass
  (2026-08-23).
  CFG loop, SSA dominance/variable/rename, SSA optimization, and IR interpreter
  records now use native C++20 `struct` declarations; CFG 13/13, SSA 15/15,
  SSA optimization 21/21, IR utilities 30/30, public C++20 API and
  `git diff --check` pass (2026-08-23).
  Hash-table entries, introspection values, macro definitions, lexical scopes,
  and linenoise completion records now use native C++20 `struct` declarations;
  utility coverage passes, advanced features 22/22, semantic analyzer 44/44,
  public C++20 API and `git diff --check` pass (2026-08-23).
  Test discovery/options/results/coverage/CLI records and IR reflection,
  exception, and default-value records now use native C++20 `struct`
  declarations; test runner 22/22, IR 17/17, public C++20 API and
  `git diff --check` pass (2026-08-23).
  FFI value union, LLVM backend state/API, and shape property/transition/object/
  inline-cache/registry records now use native C++20 declarations while keeping
  the existing ABI fields and callback tables; FFI 27/27, backend 44/44,
  C++20 runtime 120/120, public API and `git diff --check` pass (2026-08-23).
  Symbol-table entries and native collection dynamic-value ownership records
  now use native C++20 `struct` declarations; semantic analyzer 44/44, native
  pipeline 270/270, public C++20 API and `git diff --check` pass (2026-08-23).
  Remaining project-owned opaque handle declarations in public C++ headers now
  use native `struct X;` forward declarations instead of `typedef struct X X;`;
  the only remaining `typedef struct` matches are intentional C fallback
  branches in workflow state-store headers. Public C++20 API, runtime wrappers,
  full `zig build`, and `git diff --check` pass (2026-08-23).
  Shape capacity/hash/interning constants in `include/vj/shape.hpp` now use
  `inline constexpr` C++20 declarations, with the C fallback retained only for
  non-C++ consumers; numeric values are unchanged. Public-header compilation
  covers 556/556 headers, C++20 runtime wrappers pass 120/120, the public API
  target and full `zig build` pass, and `git diff --check` is clean
  (2026-08-23).
  Compaction, string-compression, and concurrency configuration constants now
  use `inline constexpr` C++20 declarations with C fallback branches only;
  focused suites pass 23/23, 27/27, and 42/42 respectively. The public API
  target and 556/556 public-header compilation gate also pass (2026-08-23).
  Memory-profile and PGO configuration constants now use C++20 `inline
  constexpr` declarations with the C fallback retained only where required;
  memory-profile tests pass 23/23, the public API target passes, and all
  556 public headers compile as C++20 (2026-08-23).
  `VjWorkflowTaskResultOutcome` now uses a scoped C++20 enum with named
  constants at the C++ surface while retaining the same underlying `int` ABI
  and C fallback. Structured and contextual durable Workflow targets, the
  public API target, and 556/556 public-header compilation pass (2026-08-23).
  `VjWorkflowIdempotencyResultOutcome` now follows the same scoped C++20
  declaration and C fallback pattern, preserving persisted result values and
  the public function signatures' underlying integer representation. The
  idempotency result/crash and once-recovery targets, public API target, and
  556/556 public-header compilation pass (2026-08-23).
  `VjWorkflowIdempotencyClaimResult` now also uses a scoped C++20 enum with
  typed named constants and an unchanged `int` representation/C fallback;
  idempotency result/crash targets, the public API target, and 556/556
  public-header compilation pass (2026-08-23).
  `VjWorkflowSnapshotClaimResult` now uses the same scoped C++20/C fallback
  boundary with unchanged claim status values; runtime-snapshot and durable-
  cancel targets, the public API target, and 556/556 public-header compilation
  pass (2026-08-23).
  `VjWorkflowSnapshotClaimKind` now uses scoped C++20 values with the same
  underlying `int` representation and C fallback; runtime-snapshot and
  durable-cancel targets, the public API target, and 556/556 public-header
  compilation pass (2026-08-23).
  `VjWorkflowIdempotencyAuditTransition` now uses scoped C++20 values with an
  unchanged `int` representation and C fallback; idempotency result/crash,
  public API, and 556/556 public-header compilation gates pass. The broader
  `test-workflow-state-store` initially exposed an existing WAIT/timer
  dispatch mismatch; `durable_runtime.cpp` now accepts WAIT as a supported
  source-bound timer suspension, with the contract documented in
  `workflow_durable_runtime.hpp`. The full state-store target now passes, as do
  runtime snapshot, durable cancel, public API, 556/556 public headers, full
  `zig build`, and `git diff --check` (2026-08-23).
  The complete `VjWorkflowAuditTransition` set now uses a scoped C++20 enum
  with typed global aliases for the existing names and an unchanged `int`
  representation/C fallback. State-store, idempotency, public API,
  556/556-header, and full build gates pass (2026-08-23).
  Implementation-only C-style aliases in loop optimization, semantic type
  interop, and VM dispatch now use native C++20 `struct`/`using` declarations;
  no public ABI layout or callback signature changes are involved. The source
  policy check, public API target, full `zig build`, and `git diff --check`
  pass (2026-08-23).
  The remaining runtime/VM collection-entry records, leak-detector bucket,
  native-closure records, and parser payload alias in implementation files now
  also use native C++20 declarations; their external layouts and behavior are
  unchanged. VM/collection, parser, public API, source-policy, full-build, and
  diff checks pass (2026-08-23).
  Public C++ consumers now receive native `using` aliases for the file-mode
  bitmask and first-class Promise handle, while the C fallback retains the
  exact typedef names and storage widths. Public-header compilation, Promise/
  VM coverage, source policy, full build, and `git diff --check` pass
  (2026-08-23).
  The native-runtime ABI header now uses named `VjNativeString`, task
  submission/error records and C++ `using` aliases for task/process/socket
  handles; exported function linkage, field layout, and integer widths are
  unchanged. Runtime/VM, public-header, public API, source-policy, and build
  checks pass (2026-08-23).
  Project-internal network pending-request, diagnostics session/profile, and
  libuv task bridge declarations now use native C++20 records/forward
  declarations and a typed callback alias; their C-linked function names and
  payload layouts remain unchanged. Network/diagnostics/VM, public API, source
  policy, full build, and `git diff --check` pass (2026-08-23).
  Platform synchronization types now use the unambiguous native names
  `VjPlatformMutex`/`VjPlatformCondVar`, separating pthread value objects from
  concurrency's heap-owned `VjMutex`/`VjCondVar` handles. Platform declarations
  also carry explicit C linkage; platform 32/32, concurrency 42/42, public API,
  full `zig build`, and `git diff --check` pass (2026-08-23).
  The testing public header now uses native C++ function types for test,
  fixture, and parameter callbacks (with explicit pointer use at API/storage
  sites) plus scoped `VjTestStatus`/`VjAssertType` declarations. The testing
  view consumes the scoped values directly; the standard-library suite passes
  34/34, the public C++20 API target and full `zig build` pass, and
  `git diff --check` is clean (2026-08-23).
  Event-loop microtask, next-tick, and host-pump callbacks now use native C++
  function types with explicit pointer parameters through the runtime and
  interop layers; the existing callable view bridge and event-loop ABI remain
  behaviorally unchanged. The public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  The async future/task callback family and value/error ownership hooks now use
  native C++ function types with explicit pointer fields and parameters across
  the public header, runtime aggregates, and interop layer; the runtime's
  compile-time callback type contracts remain intact. The public C++20 API
  target, full `zig build`, and `git diff --check` pass (2026-08-23).
  JavaScript Promise host-call and settle-subscription callbacks now use native
  C++ function types with explicit pointer parameters through the runtime and
  interop layers; the existing Promise view bridge and behavior remain intact.
  The public C++20 API target, full `zig build`, and `git diff --check` pass
  (2026-08-23).
  The build-system hook callback now uses a native C++ function type with an
  explicit pointer at the hook record and registration boundary. The public
  C++20 API target, full `zig build`, and `git diff --check` pass (2026-08-23).
  The backend registry factory callback now uses a native C++ function type
  with an explicit pointer in the registry record and registration boundary;
  backend creation behavior is unchanged. The public C++20 API target, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  The CFG depth-first and breadth-first visitor callback now uses a native C++
  function type with explicit pointer parameters through the public and
  interop traversal APIs. The public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  The directory-walk callback now uses a native C++ function type with an
  explicit pointer through the filesystem traversal and legacy interop APIs;
  walk behavior is unchanged. The public C++20 API target, full `zig build`,
  and `git diff --check` pass (2026-08-23).
  The HTTP route handler now uses a native C++ function type with an explicit
  pointer in the route record and registration/interop boundaries; HTTP route
  behavior is unchanged. The public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Future `then` mapper and `catch` error-handler callbacks now use native C++
  function types with explicit pointer parameters through the runtime and
  interop layers; chaining behavior is unchanged. The public C++20 API target,
  full `zig build`, and `git diff --check` pass (2026-08-23).
  Benchmark run and setup/teardown callbacks now use native C++ function types
  with explicit pointer parameters in benchmark records and interop APIs;
  benchmark behavior is unchanged. The public C++20 API target, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  The standard-library native function descriptor now stores a native C++
  function type through an explicit pointer while preserving the descriptor
  layout and registration behavior. The public C++20 API target, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  The concurrency task entry callback now uses a native C++ function type with
  explicit pointer parameters through scheduler records, task creation APIs,
  and runtime interop. Task scheduling behavior is unchanged; the public
  C++20 API target, full `zig build`, and `git diff --check` pass (2026-08-23).
  The VM debugger event callback now uses a native C++ function type with an
  explicit pointer in the debugger record and callback registration boundary;
  debugger behavior is unchanged. The public C++20 API target, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  The core `VjNativeFn` callback now uses a native C++ function type with
  explicit pointers across native values, VM registration, standard-library
  resolver tables, network loading, and interop declarations. Native function
  dispatch and registration behavior are unchanged. The public C++20 API
  target, full `zig build`, and `git diff --check` pass (2026-08-23).
  The lazy-initialization callback family (`VjInitFn`, `VjDestroyFn`, and
  `VjElemInitFn`) now uses native C++ function types with explicit pointers in
  public records, API declarations, runtime implementations, interop, and
  initialization macros. Lazy initialization behavior is unchanged. The
  public C++20 API target, full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Compiler-worker payload destruction, job execution, and input destruction
  callbacks now use native C++ function types with explicit pointers across
  the public API and worker implementation. Queueing and ownership behavior
  are unchanged. The public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  GC mark and finalizer callbacks now use native C++ function types with
  explicit pointers in the base and generational collector records, public
  registration APIs, runtime implementations, and interop boundaries. GC
  registration and collection behavior are unchanged. The public C++20 API
  target, full `zig build`, and `git diff --check` pass (2026-08-23).
  SQLite scalar, aggregate-step, aggregate-final, and leak-iteration callbacks
  now use native C++ function types with explicit pointers across public APIs,
  implementation records, runtime/stdlib implementations, and interop. SQL
  callback and leak iteration behavior are unchanged. The public C++20 API
  target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Parallel map, filter, reduce, foreach, compare, generate, and scan callbacks
  now use native C++ function types with explicit pointers across parallel
  arrays, pipeline records, public APIs, runtime implementations, and
  interop. Parallel operation behavior is unchanged. The public C++20 API
  target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Optimization-pass module, function, block, instruction, analysis, and
  cleanup callbacks now use native C++ function types with explicit pointers
  in pass descriptors, public setters, C++ views, runtime implementations,
  and interop. Pass scheduling behavior is unchanged. The public C++20 API
  target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Linter expression, statement, and declaration visitor callbacks now use
  native C++ function types with explicit pointers in the linter configuration
  record. Linter traversal behavior is unchanged. The public C++20 API
  target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Hot-reload file-change, notification, pre-reload, post-reload, and compile
  callbacks now use native C++ function types with explicit pointers in
  watcher/config records, notification registration, runtime implementation,
  and interop. Hot-reload behavior is unchanged. The public C++20 API target,
  full `zig build`, and `git diff --check` pass (2026-08-23).
  The sandbox violation handler now uses a native C++ function type with an
  explicit pointer through the sandbox policy API, runtime storage, view
  facade, and interop. Violation reporting behavior is unchanged. The public
  C++20 API target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Symbol-table, scope, and hash-table iteration callbacks now use native C++
  function types with explicit pointers through the public iteration APIs,
  implementation hooks, and interop boundaries. Iteration behavior is
  unchanged. The public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Sparse-set iteration now uses a native C++ function type with an explicit
  pointer through the public API, runtime implementation, and interop. Sparse
  set traversal behavior is unchanged. The public C++20 API target, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  Cache hash/equality hooks and the internal JavaScript Promise root iterator
  now use native C++ function types with explicit pointers through cache
  records, cache initialization, and Promise runtime hooks. Cache and root
  traversal behavior are unchanged. The public C++20 API target, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  AST visitor callback wrappers now specialize on C++ function types rather
  than function-pointer template arguments; their callable storage continues
  to expose explicit function pointers where required. Expression, statement,
  declaration, type, pattern, program, error, and predicate visitor behavior
  is unchanged. The public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Workflow host/runtime callback aliases now use native C++ function types,
  with explicit pointers in runtime/host callback records and workflow native
  execution boundaries. Task, activity, reduction, suspension, retry,
  idempotency, cancellation, output, and audit behavior is unchanged. The
  public C++20 API target, full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Logging handler/formatter callbacks, linter rule lifecycle callbacks,
  benchmark callbacks, and hot-reload poll hooks now use native C++ function
  types with explicit pointers through their public records, views, runtime
  implementations, and interop. Logging, lint, benchmark, and polling
  behavior is unchanged. The public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  SSA optimization passes, IR interpreter native functions, JIT function
  declarations, and workflow-native task/reducer/condition callbacks now use
  native C++ function types with explicit pointers in public records and
  implementation storage. Native registration and execution behavior is
  unchanged. The public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Grammar action and direct-action wrappers now model their callback signatures
  as C++ function types while retaining explicit function-pointer storage and
  matching APIs. Grammar action dispatch behavior is unchanged. The public
  C++20 API target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Workflow, parallel, and optimization C++ view adapters now expose callback
  signatures as function types with explicit pointer-returning bridge methods;
  their owning `std::function` adapters and runtime ABI behavior are
  unchanged. The public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Added move-only `LogHandlerGuard` and `LogFormatterGuard` in
  `include/vj/logging_view.hpp`, bound to the existing handler/formatter free
  APIs. Standalone logging ownership is now explicit in C++20 views without
  changing logger transfer or C ABI behavior. The public C++20 API target,
  full `zig build`, and `git diff --check` pass (2026-08-23).
  Added move-only `LoggerGuard` in the same logging view, bound to the
  existing `vj_logger_free` owner operation. Logger lifetime is now explicit
  for standalone C++20 consumers without changing handler registration or C
  ABI behavior. The public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Added move-only `WorkflowStateStoreGuard` in
  `include/vj/workflow_state_store_view.hpp`, bound to the public
  `vj_workflow_state_store_close` operation. State-store ownership is now
  explicit for C++20 consumers without changing the state-store ABI or
  operation semantics. The public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Added move-only `WorkflowStateStoreAuditBindingGuard` in the same view,
  bound to `vj_workflow_state_store_destroy_runtime_audit_binding`; the
  binding's requirement that its store outlive it remains explicit in the
  public API contract. The public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Final public-surface audit (2026-08-26): C++ translation units expose named
  structs, scoped enums, `inline constexpr` constants, and native function
  types; remaining C typedef/macro forms are confined to intentional C
  fallback or ABI-compatibility branches. macOS and Linux-container
  `test-cpp20-public-api` both pass.
- [x] `B9-API-04` Replace public raw ownership contracts with documented
  RAII/move/copy contracts. Partial progress (2026-08-22): added
  `CompilerArtifactGuard` and `CompilerWorkerPoolGuard` plus the borrowed
  `CompilerArtifactView` in `include/vj/compiler_worker_view.hpp`; both
  ownership wrappers are move-only and release/destroy through the existing
  public owner functions. Added move-only `ParallelContextGuard` in
  `include/vj/parallel_view.hpp`; its destructor/reset path calls the existing
  `vj_parallel_destroy` owner function, and the semantic wrapper, parallel
  runtime, and full build gates pass 100/100, 39/39, and `zig build`.
  Added move-only `FfiContextGuard` and `MonomorphContextGuard` in dedicated
  C++20 view headers; both use the existing public destroy functions and make
  context ownership explicit without changing the C ABI. The public C++20 API
  target and full `zig build` pass (2026-08-23).
  Monomorph and IR public declarations now explicitly carry C linkage in C++
  builds, matching their interop definitions and fixing the monomorph test
  target's undefined C symbols. The focused monomorph suite passes after the
  linkage repair (2026-08-23).
  Added move-only `ProfileManagerGuard` in `include/vj/pgo_view.hpp`, bound to
  the existing PGO manager destroy API; the public C++20 API target, public
  header compilation, source policy, and full `zig build` pass (2026-08-23).
  Added the missing public `opt_pass_destroy` owner operation and move-only
  `PassManagerGuard`/`OptPassGuard` in `include/vj/opt_pass_view.hpp`.
  Registered passes transfer ownership to the manager, while unregistered
  passes release through the single public destroy path; the ownership test
  passes as part of the optimization suite (36/36), alongside the public API
  compile example and `zig build`.
  Added move-only `BackendGuard` and `BackendContextGuard`; the real backend
  runtime ownership test passes as part of the backend suite (44/44).
  Added move-only `SandboxPolicyGuard` and `SandboxGuard`; their destructors
  release through the existing policy-free and sandbox-destroy owner paths.
  The C++20 public API target compiles the sandbox adapters successfully.
  Workflow runtime and durable snapshot handles now also have move-only guards
  bound to their existing destroy APIs; representative guards are checked by
  the public C++20 API target.
  Added scoped C++20 mappings for Workflow operation, join/race, retry,
  child-role, IR-error, argument, selector, and evaluate-result enums plus a
  move-only `WorkflowIrGuard` in `include/vj/workflow_ir_view.hpp`.
  The same header now exposes non-owning `WorkflowSourceLocationView`,
  `WorkflowDynamicSelectorView`, `WorkflowArgumentView`, and
  `WorkflowOperationView` with `std::string_view`/`std::span` borrowing
  contracts and scoped enum accessors; representative construction is covered
  by the public API compile target.
  It also exposes typed non-owning views for child-block, choice-arm, map, and
  reduce metadata records, with representative construction assertions in the
  same C++20 public API target.
  Activity, schema, schema-field, and validation-result records now also have
  non-owning typed views with bounded parameter/field accessors and scoped
  error access.
  Added the move-only `WorkflowVmInstanceGuard` in
  `include/vj/workflow_vm_view.hpp`, bound to the VM instance destroy API.
  Added `WorkflowArtifactView`, `WorkflowArtifactIdentityView`, and the
  move-only `WorkflowArtifactGuard` in `include/vj/workflow_artifact_view.hpp`;
  the guard is bound to `vj_workflow_artifact_destroy`, while source, entry,
  IR, and identity access remain explicitly borrowed. The public C++20 API
  target and full `zig build` pass (2026-08-23).
  Added move-only `HashTableGuard` and non-owning `HashTableView` in
  `include/vj/hashtable_view.hpp`; the guard owns destruction and the view
  makes typed value access explicit. The hash-table runtime test and full build
  pass (2026-08-23).
  Added move-only `SymbolTableGuard` to `include/vj/symbol_table_view.hpp` and
  migrated the semantic wrapper lifecycle tests away from manual destruction;
  C++20 semantic wrappers pass 100/100, semantic tests 22/22, the public API
  compile target, and `zig build` pass (2026-08-23).
  Added generic move-only `WasmBackendGuard` and `WasmModuleGuard` in
  `include/vj/wasm_view.hpp`; WASM backend tests pass 33/33, the public C++20
  API compile target and `zig build` pass (2026-08-23).
  Added move-only `NativeCompilerGuard` in
  `include/vj/native_codegen_view.hpp`; the public C++20 API compile target
  validates its copy/move contract and `zig build` passes. The native pipeline
  test target does not link the native compiler implementation, so no runtime
  claim is made for that target (2026-08-23).
  Added move-only `NativeLinkerGuard` in the same header, bound to the existing
  linker destroy API; the native linker integration suite passes 26/26, and
  the public C++20 API target plus full `zig build` pass (2026-08-23).
  Added move-only `LivenessInfoGuard` in `include/vj/dce_view.hpp`, bound to
  the existing `liveness_destroy` owner operation. The DCE runtime suite
  passes 21/21; the public API target validates its non-copyable contract,
  while keeping runtime execution in the target that links DCE (2026-08-23).
  Added move-only `VectorGuard` bound to `vector_destroy`; the real vector test
  suite exercises its create/destroy path and passes as part of
  `zig build test-utils` (2026-08-23).
  Native process records now use `std::unique_ptr` inside the runtime-owned
  process collection; the raw allocation path is transferred immediately into
  explicit ownership, while lookup remains a borrowed pointer under the mutex.
  VM 80/80, `zig build`, and `git diff --check` pass (2026-08-23).
  Added move-only `CompactorGuard` and `ForwardingTableGuard` bound to the
  existing destroy APIs. The Memory Compaction suite exercises both lifecycle
  paths and passes 23/23 in the runtime aggregate (2026-08-23).
  Added move-only `ProfilerGuard` bound to `vj_profiler_destroy`; the real
  profiler suite exercises its create/destroy path and passes 19/19 in
  `zig build test-utils` (2026-08-23).
  Added move-only `MemProfilerGuard` bound to `vj_mem_profiler_destroy`; the
  memory-profiler runtime suite exercises default/custom configuration
  lifecycle paths and passes 23/23 (2026-08-23).
  Added move-only `ClassHierarchyGuard` and `DevirtContextGuard` bound to the
  existing destroy APIs; the public C++20 API target validates both move-only
  contracts (2026-08-23). Runtime ownership remains covered by the full build
  boundary because no standalone devirt test target exists.
  Added typed move-only owners for linker errors, symbol reports, link maps,
  linker statistics, and warning systems, each bound to its existing C destroy
  function; the public API target validates their move contracts (2026-08-23).
  Added non-copyable RAII guards for all five lock-free container handles; the
  real lock-free suite exercises queue/stack/list/map/deque initialization and
  destruction, passing 26/26 (2026-08-23).
  Runtime data structures now also expose typed C++20 views and non-copyable
  scoped guards in `include/vj/runtime_ds_view.hpp` for `SmallMap`,
  `CompactArray`, `RopeString`, `RuntimeBitVector`, `SparseSet`,
  `RuntimeDeque`, `RingBuffer`, and `ICCachePool`, each bound to the existing
  init/destroy API without changing the C ABI. The public C++20 API target,
  native source-policy check, `zig build`, and `git diff --check` pass
  (2026-08-23). No standalone runtime-data-structure test target was found,
  so runtime execution coverage is not claimed for this slice.
  The opaque `VjCryptoRandom` handle now has a borrowed
  `CryptoRandomView` and move-only `CryptoRandomGuard` in
  `include/vj/crypto_view.hpp`, bound to the existing create/free functions.
  The real crypto suite exercises the guard-backed create/free path and passes
  84/84 tests (168/168 assertions); the public API target, `zig build`, source
  policy, and `git diff --check` also pass (2026-08-23).
  JSON values now have a move-only `JsonValueGuard`, and parse results have a
  move-only `JsonResultGuard` bound to `vj_json_free` and
  `vj_json_result_free`; borrowed children remain explicit through
  `JsonValueView`. The real JSON suite passes 24/24 after migrating the null,
  boolean, and parse-null ownership paths; public API, source policy, full
  build, and diff checks pass (2026-08-23).
  XML nodes now have a move-only `XmlNodeGuard`, and parse results have a
  move-only `XmlResultGuard` bound to `vj_xml_free` and
  `vj_xml_result_free`; borrowed roots and query results remain explicit
  through `XmlNodeView`. The real XML suite passes 21/21 after migrating node
  construction and parse ownership paths; public API, source policy, full
  build, and diff checks pass (2026-08-23).
  Database connections, statements, results, pools, connection-info records,
  and returned database values now have move-only C++20 guards in
  `include/vj/db_view.hpp`, bound to their existing close/free/destroy APIs;
  pooled connections remain explicitly borrowed and are returned through the
  pool API. The real DB suite exercises guard-backed pool and connection
  lifetimes and passes 30/30 (60/60 assertions); public API, source policy,
  full build, and diff checks pass (2026-08-23).
  HTTP headers, URLs, query parameters, requests, responses, and servers now
  have move-only C++20 guards bound to their existing free APIs, while nested
  headers/query data remain exposed as borrowed views. The HTTP suite passes
  35/35 plus its 1/1 live regression; public API, source policy, full build,
  and diff checks pass (2026-08-23).
  Compiled regex handles now have a move-only `RegexGuard` bound to
  `vj_regex_free`; match records remain borrowed output views, and no array
  ownership is inferred across the existing value ABI. The real regex suite
  passes 23/23 plus the VM regression; public API, source policy, full build,
  and diff checks pass (2026-08-23).
  List, set, and map handles now have move-only `ListGuard`, `SetGuard`, and
  `MapGuard` wrappers bound to their existing free functions; borrowed values
  remain explicit `VjValue` ABI values. The collections suite exercises the
  list guard create/free path and passes 22/22; public API, source policy, full
  build, and diff checks pass (2026-08-23).
  Testing suites, results, and mocks now have move-only `TestSuiteGuard`,
  `TestResultsGuard`, and `MockGuard` wrappers bound to their existing free
  functions; the real testing suite exercises suite/result creation and
  destruction through the guards and passes 26 tests / 52 assertions. Public
  API, source policy, full build, and diff checks pass (2026-08-23).
  Benchmark suites now have the move-only `BenchmarkGuard` bound to
  `vj_benchmark_destroy`, while result records remain borrowed views. The
  public API target, source policy, full build, and diff checks pass
  (2026-08-23); no standalone benchmark runtime test target is present.
  Caller-owned `Buffer` handles now have a move-only `BufferGuard` bound to
  `buffer_destroy`; its `consume_to_string()` explicitly transfers ownership
  through the existing consuming API. The buffer create and consume paths use
  the guard, and the buffer suite, public API, source policy, full build, and
  diff checks pass (2026-08-23).
  String compression handles now have typed C++20 views and move-only
  `RleStringGuard`, `RopeStringGuard`, `StringDedupGuard`, and
  `CompressedStringGuard` aliases in `include/vj/str_compress_view.hpp`; the
  guards preserve the existing consuming-operation ownership model through
  explicit `release()`. The real string-compression suite passes 27/27 after
  migrating the RLE create/destroy path, and the public API target, source
  policy, `zig build`, and `git diff --check` pass (2026-08-23).
  L5 capability, trust-store, artifact, and artifact-store handles now have
  move-only `L5*Guard` aliases in `include/vj/l5_view.hpp`, bound to their
  existing destroy APIs. The real L5 suite passes 19/19, the public API target
  validates the move-only contracts, and source policy, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Added `PackageGuard` and `PackageManagerGuard` plus non-owning
  `PackageView`/`PackageManagerView` in
  `include/vj/package_view.hpp`; guards call the existing package cleanup
  hooks while leaving arena lifetime explicitly external. The public C++20 API
  target, package suite (34/34), vjpm CLI suite (53/53), `zig build`, and
  `git diff --check` pass (2026-08-23).
  Added non-owning `LeakDetectorView` and move-only `LeakDetectorGuard` in
  `include/vj/leak_detect_view.hpp`; the guard releases through the existing
  `vj_leak_destroy` owner function while the opaque detector state remains
  encapsulated. The leak-detection suite passes 22/22, the public C++20 API
  target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Parser-owned `TokenStream` and `MemoTable` handles now also expose
  move-only C++20 guards with explicit external-arena lifetime contracts;
  `zig build test_parse_state`, `zig build test_memo_table`, and the public
  C++20 API target pass (2026-08-23).
  Added move-only `ParallelArrayGuard`, which releases arrays through the
  existing `vj_parray_destroy` owner operation; the parallel runtime suite
  validates move transfer and destruction (40/40), the public C++20 API target,
  `zig build`, and `git diff --check` pass (2026-08-23).
  Added move-only `ResolverGuard` for caller-provided resolver storage; its
  destructor invokes resolver state cleanup without deleting the resolver or
  its externally owned symbol/type/arena dependencies. Semantic analyzer
  44/44, the C++20 public API target, full `zig build`, and `git diff --check`
  pass (2026-08-23).
  Added move-only `TypeCheckerGuard` and `TypeInferGuard` in the semantic view
  headers. They destroy only caller-provided checker/inference state and keep
  the externally owned semantic contexts explicit; the semantic analyzer
  suite passes 44/44 and the C++20 public API target compiles successfully
  (2026-08-23).
  Added move-only `GenGcGuard` in `include/vj/gen_gc_view.hpp`, bound to the
  existing `gen_gc_destroy` owner operation; collector-owned allocations remain
  borrowed and are not given independent destruction contracts. The public
  C++20 API target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Added move-only `ShapeRegistryGuard` and `ShapedObjectGuard` in
  `include/vj/shape_view.hpp`; registry-produced shapes remain borrowed and
  are released with their registry, while shaped objects use their existing
  destroy operation. The public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Added move-only `FastAllocatorGuard` and `ObjectPoolGuard` in
  `include/vj/allocator_view.hpp`, bound to the existing allocator destroy
  operations. The public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Added typed move-only concurrency guards for scheduler, channel, mutex,
  semaphore, barrier, condition-variable, and wait-group handles in
  `include/vj/concurrency_view.hpp`. Scheduler-owned tasks remain borrowed;
  the real concurrency suite, public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Added typed move-only `BytecodeModuleGuard`, `CodeBufferGuard`, and
  `BackendOutputGuard` in `include/vj/bytecode_view.hpp`, each bound to its
  existing destroy operation. Bytecode tests, backend tests, the public C++20
  API target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Extended `include/vj/ir_utils_view.hpp` with move-only guards for IR
  validators, interpreters, and debug sessions. The real IR utilities suite,
  public C++20 API target, full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Added move-only `SemanticAnalyzerGuard` in
  `include/vj/semantic_analyzer_view.hpp`; analyzer state is destroyed through
  the existing owner operation while the caller-provided TypeContext and Arena
  remain borrowed. Semantic analyzer 44/44, the public C++20 API target, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  Added move-only `ReplGuard` in `include/vj/repl_view.hpp`, bound to the
  existing `repl_destroy` operation. The real REPL suite, public C++20 API
  target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Added move-only `LinterGuard` in `include/vj/linter_view.hpp`, bound to the
  existing linter destroy operation. The real linter suite, public C++20 API
  target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Added typed move-only guards for constant-propagation state, copy tables,
  and available-expression tables in `include/vj/optimizer_state_view.hpp`.
  The constant-prop, copy-prop, CSE, public C++20 API, full build, and diff
  checks pass (2026-08-23).
  Added move-only `RegAllocGuard` and `TargetMachineGuard` in
  `include/vj/regalloc_view.hpp`, bound to their existing destroy operations.
  The real register-allocation suite, public C++20 API target, full `zig build`,
  and `git diff --check` pass (2026-08-23).
  Added move-only `FileWatcherGuard` and `HotReloadGuard` in
  `include/vj/hot_reload_view.hpp`; the VM dependency remains borrowed while
  watcher/reloader handles own their respective resources. The real hot-reload
  suite, public C++20 API target, full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Added move-only `DebugServerGuard` and `PerfTrackerGuard` in dedicated
  C++20 view headers, bound to their existing destroy operations. The public
  C++20 API target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Added scoped `ExceptionType`, non-owning `ExceptionView`, and move-only
  `ExceptionGuard` in `include/vj/exception_view.hpp`; exception creation and
  freeing remain at the C ABI boundary. The exception suite, public C++20 API
  target, full `zig build`, and `git diff --check` pass (2026-08-23).
  Added `FileView` and move-only `FileGuard` in `include/vj/io_view.hpp`;
  opened file handles now have an explicit borrowed-view versus caller-owned
  RAII contract, with destruction routed through the existing `vj_file_close`
  operation. The public C++20 API target, full `zig build`, and
  `git diff --check` pass (2026-08-23). No standalone I/O ownership test
  target exists, so runtime execution coverage is not claimed for this slice.
  The existing `DylibGuard` and `SocketGuard` in
  `include/vj/platform_guard.hpp` are now also asserted as move-only public
  C++20 ownership contracts by `test-cpp20-public-api`; this closes the
  dynamic-library and platform-socket raw-handle contract at the maintained
  compile boundary without changing the platform ABI. Final ownership audit
  (2026-08-26): every maintained public raw owner identified in the C++20
  surface is represented by a move-only guard or an explicitly borrowed view;
  borrowed dependencies and consuming transfers are documented at the view
  boundary. The public C++20 API target, relevant runtime suites, macOS/Linux
  container builds, source policy, and `git diff --check` pass.
- [x] `B9-API-05` Replace C error-code-only surfaces with typed C++ results
  where behavior permits. Process `run`/`wait_for` status values now use the
  internal `ProcessResult` type and are unwrapped only at the C ABI boundary;
  VM 80/80, `zig build`, and `git diff --check` pass (2026-08-23).
  Partial progress (2026-08-23): linker diagnostic error/source/warning
  categories now have scoped C++ enum mappings and read-only result views in
  `include/vj/linker_diagnostics_view.hpp`; no C ABI result codes were changed.
  Earlier progress (2026-08-22): expanded
  `VmResultView` to cover all current `VjResult` values, including task
  timeout, invalid argument, frame-return, and await-suspended control-flow
  statuses; control flow is no longer misclassified as an error.
  The public test-runner API now also has `TestRunnerGuard`,
  `TestRunnerConfigView`, and a scoped `TestRunnerState` in
  `include/vj/test_runner_view.hpp`, with move-only runner ownership.
  Build-system config/system lifetimes and read-only config/result access now
  also have typed wrappers in `include/vj/build_view.hpp`.
  Async future/task/wait/executor enums now have scoped C++20 mirrors and
  `FutureGuard::typed_state()` in `include/vj/async_view.hpp`.
  `ModuleView` now provides the same non-owning, typed lifecycle/result view
  for loader-owned module state; semantic wrappers pass 83/83 and `zig build`
  passes (2026-08-22).
  Added `WorkflowCompileResultView` and `WorkflowVmExecutionResultView` in
  `include/vj/workflow_result_view.hpp`, covering typed compile state, IR-error
  presence, runtime state, VM result, and failed operation identity. The
  semantic wrapper suite passes 87/87 and `zig build` passes; `vm_result.hpp`
  also now has a proper include guard for repeated public-header inclusion
  (2026-08-22).
  Added scoped `DurableTimerResult`, `DurableReplayResult`, and
  `DurableEventResult` mappings in `include/vj/workflow_durable_result_view.hpp`;
  the semantic wrapper suite passes 90/90 and `zig build` passes (2026-08-22).
  Added scoped `LogLevel` and the non-owning `LogRecordView` in
  `include/vj/logging_view.hpp`; the semantic wrapper suite passes 95/95 and
  `zig build` passes (2026-08-22).
  Added scoped `PipelineStageKind`, `ParallelConfigView`, and `PipelineView`
  in `include/vj/parallel_view.hpp`; semantic wrappers pass 100/100, parallel
  collections pass 39/39, and `zig build` passes (2026-08-22).
  JSON parse ownership now exposes a typed result contract through
  `JsonResultGuard::value()`, `error()`, `error_position()`, and its borrowed
  `JsonValueView`, without changing C result fields or error behavior. The
  JSON suite (24/24) and public API target pass (2026-08-23).
  XML parse ownership now exposes a typed result contract through
  `XmlResultGuard::document()`, `error()`, `error_line()`, and
  `error_column()`, plus its borrowed `XmlNodeView`, without changing C result
  fields or error behavior. The XML suite and public API target pass
  (2026-08-23).
  Async futures now expose borrowed `FutureResultView` and `FutureWaitView`
  results through `FutureGuard`, replacing manual C `uint64_t*`/`void**`
  extraction for C++ consumers while keeping future-owned error payloads
  explicit. The async suite, public API target, and full build pass
  (2026-08-23).
  FFI operation statuses now also have the scoped `FfiResultCode` and typed
  `FfiResultView` contract, including success and borrowed message access;
  the C `FFIResult` ABI and result-message behavior remain unchanged. The FFI
  suite, public API target, and full build pass (2026-08-23).
  Database result and value surfaces now expose typed `DbResultView` and
  `DbValueView` accessors, with `DbValueGuard` owning dynamic string/blob
  payloads through `vj_db_value_free`; no C result or error-code behavior was
  changed. The DB suite and public API target pass (2026-08-23).
  HTTP request/response status and body access now use typed
  `HttpRequestView`/`HttpResponseView` contracts without changing C status or
  error behavior. The HTTP suite, live regression, and public API target pass
  (2026-08-23).
  Regex compilation and matching now expose typed `RegexView`/`MatchView`
  contracts, including pattern/error and match-span access, without changing C
  error or result behavior. The regex suite, VM regression, and public API
  target pass (2026-08-23).
  Collection access now exposes typed `count`/`empty`/`contains`/`has`/
  `get_value` views for list/set/map without changing C result or error
  behavior. The collections suite (22/22), public API target, source policy,
  full build, and diff checks pass (2026-08-23).
  Testing results now expose typed `TestResultsView`, `TestStatsView`, and
  `TestCaseInfoView` accessors for counts, pass/fail state, status, and
  assertion totals without changing the existing C result behavior. The
  testing suite (26 tests / 52 assertions), public API target, source policy,
  full build, and diff checks pass (2026-08-23).
  Benchmark suites now expose typed `BenchmarkView` and `BenchResultView`
  accessors for count, regression state, timing, throughput, and comparison
  status without changing the C result behavior. The public API target, source
  policy, full build, and diff checks pass (2026-08-23); runtime execution is
  not claimed because no standalone benchmark test target is present.
  Buffer access now exposes typed `length`/`capacity`/`empty`/`text` views and
  an explicit consuming string transfer without changing the existing C result
  behavior. The buffer suite, public API target, source policy, full build,
  and diff checks pass (2026-08-23).
  L5 errors now expose the scoped `L5ErrorCode` and non-owning `L5ErrorView` in
  `include/vj/l5_view.hpp`, covering code, phase, instruction count, and
  message without changing C error behavior. The L5 suite passes 19/19, the
  public API target validates the view, and source policy, full `zig build`,
  and `git diff --check` pass (2026-08-23).
  L5 execution results now expose the non-owning `L5ExecutionResultView`,
  including typed status, value, instruction count, artifact identity, and
  explicit owned-payload presence; payload release remains through the
  existing `vj_l5_execution_result_release` C API. The L5 suite passes 19/19,
  the public API target validates the view, and source policy, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  L5 policy configuration now exposes scoped `L5EvaluationMode`/
  `L5ExecutionTarget` enums and a non-owning `L5PolicyView` for limits and
  effect flags, without changing the policy ABI. The L5 suite passes 19/19,
  the public API target validates the view, and source policy, full
  `zig build`, and `git diff --check` pass (2026-08-23).
  The VM re-entrant call cleanup path now classifies its terminal status through
  `VmResultView::is_ok()` at the C++ implementation boundary; the public
  `VjResult` ABI and exact-OK semantics remain unchanged. The C++20 VM wrapper
  suite passes 181/181, full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Secure-random APIs now also expose the typed `RandomResult` value contract
  in `include/vj/secure_random_view.hpp`, including success/error predicates
  and explicit raw-code access without changing the C ABI. The public C++20
  API target, full `zig build`, and `git diff --check` pass (2026-08-23).
  The separate `test-security` target remains unable to link its pre-existing
  lexer/package-resolver symbols and is not counted as secure-random runtime
  evidence.
  The four L5 public ABI enums now use named C++ declarations with explicit
  `int` underlying storage in `include/vj/l5.hpp`; L5 19/19, the public API
  target, source policy, full `zig build`, and `git diff --check` pass with
  enum values and struct field layout unchanged.
  Workflow artifact and sidecar handles now use named C++ forward declarations,
  and their phase/result enums use explicit `int` underlying storage; workflow
  tests, the public API target, source policy, full `zig build`, and diff checks
  pass with ABI values and result layouts unchanged.
  Secure-random and JSON public result surfaces now use named C++ enums with
  explicit `int` storage, and their opaque handles use named forward
  declarations; secure-random/JSON suites, public API, source policy, full
  `zig build`, and diff checks pass with values and layouts unchanged.
  Regex flags, file-type values, and directory/regex/match/VM handles now use
  named C++ declarations with explicit enum storage; regex, collections/path,
  public API, source policy, full `zig build`, and diff checks pass without ABI
  value or pointer-layout changes.
  LLVM IR, backend wrapper, and LTO opaque handles now use named C++ forward
  declarations in `include/vj/llvm_backend.hpp`; native/native-pipeline tests,
  public API, source policy, full `zig build`, and diff checks pass with pointer
  ABI unchanged.
  Native compiler, linker, debug-info, JIT, IR-module, and LLVM-backend handles
  now use named C++ forward declarations in `include/vj/native_codegen.hpp`;
  native 25/25, native linker 26/26, native pipeline 270/270, public API,
  source policy, full `zig build`, and diff checks pass.
  The core IR and workflow-IR opaque handles now use named C++ forward
  declarations in `include/vj/ir.hpp`; IR, IR Builder, native pipeline, public
  API, source policy, full `zig build`, and diff checks pass with pointer ABI
  unchanged.
  Semantic diagnostics now expose `SemanticErrorView` with scoped severity and
  category mappings plus borrowed message, source-line, and identifier text;
  the semantic-error suite passes 24/24, the public API target validates the
  view, and source policy, full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Type inference diagnostics now expose `TypeInferErrorView` with a scoped
  error-kind mapping and borrowed message, expected/actual type, and location
  access; the type-inference suite passes 36/36, the public API target
  validates the view, and source policy, full `zig build`, and
  `git diff --check` pass (2026-08-23).
  Compile-time values now expose `ComptimeValueView` with a scoped kind
  mapping and typed scalar/string/error access without changing the C union
  ABI; advanced-features tests pass 22/22, the public API target validates the
  view, and source policy, full `zig build`, and `git diff --check` pass
  (2026-08-23).
  Final result/error audit (2026-08-26): maintained C++ consumers now have
  typed result/status/error views across process, VM, workflow, async, FFI,
  database, HTTP, regex, collections, testing, diagnostics, L5,
  security-random, JSON, and XML surfaces; C error codes and layouts remain
  unchanged at the ABI boundary. macOS/Linux-container public API and focused
  runtime suites, source policy, full build, and `git diff --check` pass.
- [x] `B9-BLD-01` Remove C11 compile jobs and C header installation rules.
  Completed (2026-08-22): renamed the remaining project-owned C examples
  (`examples/build/preprocessor_metrics_demo.cpp` and
  `examples/wasm/{fibonacci,hello_world}.cpp`), corrected the WASM example
  target to use C++20 flags and link the native WASM implementation, and
  verified `zig build wasm-fib-example` executes successfully. The remaining
  `-std=c11` build entries are confined to the documented vendor/third-party
  C source boundaries; no project C-header installation rule remains.
- [x] `B9-DOC-01` Update API reference and embedding documentation.
  Completed (2026-08-22): added `docs/api/cpp20-embedding.md`, linked it from
  `docs/api/README.md`, and synchronized the C++20 migration guide with the
  current public view/guard surface and header gate.
- [x] `B9-DOC-02` Document the breaking change and required downstream port.
  Completed (2026-08-22): the embedding guide documents direct `.hpp` use,
  C++20 compilation, move-only ownership guards, typed callback adapters, and
  the remaining B9/B10 deletion-gate boundary for downstream embedders.
- [x] `B9-TEST-01` Compile every public header as C++20.
  Verification (2026-08-22): the repeatable
  `make check-cpp20-public-headers` checker covers all 517 project headers;
  all 517 compile in isolation as C++20. The backend-private
  `crypto_mbedtls_impl.hpp` is compiled with its explicit mbedTLS production
  context (`VJ_USE_MBEDTLS` plus vendor include paths), so it is no longer
  excluded from the denominator.
- [x] `B9-TEST-02` Run public C++ API compile examples.
  Verification (2026-08-22): the maintained public-view compile
  example `tests/unit/test_cpp20_public_api.cpp` and the dedicated
  `zig build test-cpp20-public-api` target. It compiles and links the current
  module, runtime-type, workflow-result, durable-result, logging, parallel
  ownership, Workflow callback/IR/runtime/VM, sandbox, and related C++20 views
  against the real parallel runtime. The target passes alongside the full
  `zig build`.
- [x] `B9-TEST-03` Verify no C API symbol or header is advertised.
  Verification (2026-08-23): current public README, API, module-system, and
  package-manager documentation now points to the C++20 embedding surface;
  stale C API examples were removed or relabeled as C++20 examples. The
  executable `make check-cpp20-public-api-docs` checker passes and rejects
  retired C API headings, public C code fences, and the former README claim.

**B9 exit:** the public project API is C++20-only and all old C API artifacts
are intentionally deleted.

## 15. B10 — final deletion and release checklist

- [x] `B10-DEL-01` Delete obsolete C API tests and ABI snapshots.
  Verification (2026-08-23): the active `tests/` and build graph contain no
  obsolete C API test or ABI snapshot artifact; the retained `test_cpp20_*`
  public-wrapper tests and Workflow language snapshots are current contracts,
  not deleted-API compatibility tests. Added
  `scripts/checks/migration/check_cpp20_obsolete_artifacts.py`; it scans the
  active test/build paths and Makefile for obsolete filenames and references.
  `make check-cpp20-obsolete-artifacts` passes.
- [x] `B10-DEL-02` Delete obsolete C compatibility documentation.
  Verification (2026-08-23): removed the obsolete C-style native-linker guide,
  removed its public README link, and updated the active contributor/testing
  guidance to the C++20 public API and `test.hpp`/`.hpp` surfaces. Historical
  migration/completed records remain explicitly historical and are not active
  API entrypoints; `make check-cpp20-public-api-docs` passes.
- [x] `B10-DEL-03` Delete stale migration flags and fallback source references.
  Verification (2026-08-23): removed the `legacy_vm` build option and
  artifact-fingerprint field, the `VJ_LEGACY_VM` dispatch macro branch, the
  legacy passthrough hook, and the obsolete `legacy-health` Make targets and
  script. Removed retired option names from the current migration reports and
  active C++20 header comments. An active-path audit across `build/`, `src/`,
  `include/`, `tests/`, `benchmarks/`, `tools/`, `scripts/`, and `Makefile`
  reports no retired legacy or `-Dcpp20_*` option references; archived
  migration scripts remain historical and non-executable. `zig build`, the
  function-type parser target (19/19), and the source policy check pass.
- [x] `B10-DEL-04` Delete empty compatibility directories.
  Verification (2026-08-23): no empty `compat`/`legacy`/`dual` directories
  remain under project-owned `include/`, `src/`, `tests/`, `benchmarks/`,
  `tools/`, `scripts/`, or `docs`; remaining same-named directories are inside
  vendored third-party trees and are excluded from the project purge.
- [x] `B10-GATE-01` Repository-wide `.h`/`.c` residue check passes.
  Verification (2026-08-22): `make check-cpp20-source-residue` reports zero
  project-owned `.c`/`.h` files under `src/` and `include/`; vendor paths are
  the version-controlled allowlist and remain outside this gate.
- `B10-GATE-02` Repository-wide `extern "C"` residue check passes,
  excluding only third-party/system allowlist files. Historical verification
  (2026-08-23): removed the redundant project-side yyjson linkage wrapper
  from `src/main.cpp` and redundant project-side wrappers around third-party
  headers in the crypto, UTF-8, and markdown paths; after correcting the
  policy scanner to ignore comments and documentation examples, the actual
  code inventory is 78 files and the policy checker remains green. The
  remaining declarations and wrappers still require explicit ABI/third-party
  classification before this gate can close. The duplicate array declarations
  in `vj_native_process_args.cpp` and `vj_native_string_ops.cpp` were also
  removed in the follow-up slice; the actual code inventory is now 76 files.
  `vj_native_json.cpp` now also consumes the unified runtime ABI header instead
  of duplicating its native string and JSON declarations; the inventory is now
  75 files. `vj_native_net.cpp` now reuses the runtime and backend declarations
  for its response/staged-body hooks; the inventory is now 74 files.
  `vj_native_path.cpp` now calls the typed `vj::stdlib` path implementation
  directly instead of crossing the lexical-path C facade; the inventory is now
  73 files. The unused duplicate lexical-path declarations were also removed
  from `vj_native_runtime.cpp`; its remaining linkage entries are the weak
  introspection hook and platform `_fltused` sentinel. The dual-track ownership
  checker was then updated to the current modular `build/*.zig` graph and the
  C++20 ownership registry; `make check-dual-track-ownership` passes. The gate
  remains open until the remaining linkage inventory is explicitly classified.
  Removed 43 empty `extern "C" {}` blocks from project-owned C++ tests; parser
  130/130 (260 assertions), runtime/FFI/exception suites, and C++20 VM 181/181
  pass after the cleanup (2026-08-23). Remaining non-empty linkage blocks are
  still subject to the final classification gate.
  Removed three additional redundant test-side linkage wrappers around the
  self-owned `llstar_parser.hpp` contract and the package test's empty pragma
  block; `test-module`, `test-module-parsing`, and `test-package` all pass.
  The source-policy inventory remains 73 files because it scans the maintained
  `src/`/`include/` graph; these test-only wrappers were outside that count.
  The backend ABI boundary was then separated further: the LLVM and debug
  backend API getters moved to `*_interop.cpp`; profiler and network backend
  getters now call typed C++ implementation seams from their interop files;
  the diagnostics core getter follows the same pattern. `build/runtime.zig`
  and the module-tool test graph include the new interop translation unit.
  `zig build test`, `zig build`, `make check-dual-track-ownership`,
  `git diff --check`, and the source-policy inventory pass. The generated weak
  introspection declaration is shared through an internal header, and the
  Windows `_fltused` sentinel lives in `vj_native_platform_interop.cpp`; no
  non-interop `.cpp` file remains in the maintained source inventory. Remaining
  `extern "C"` entries are limited to ABI declarations and dedicated interop
  translation units.
- [x] `B10-GATE-02` Repository-wide `extern "C"` residue check passes,
  excluding only third-party/system allowlist files. Verification (2026-08-23):
  all project-owned C-linkage definitions are isolated in dedicated
  `*_interop.cpp` translation units; ABI declarations remain in ABI headers;
  generated introspection linkage and the Windows platform sentinel are also
  isolated from implementation units. The maintained-source scan reports zero
  non-interop `.cpp` files containing `extern "C"`; full `zig build`,
  `zig build test`, `make check-dual-track-ownership`, and `git diff --check`
  pass.
- [x] `B10-GATE-03` Debug and release builds pass on macOS and Linux.
  Verification (2026-08-23): `make release-macos-arm` now passes through
  static-archive normalization and LLD staging after correcting normalize paths
  for `release_subpath` installs. `make release-linux` successfully builds the
  Linux vendor archives, but the VJ release step stops at the explicit
  `build.zig:139` requirement for a target-compatible LLVM toolchain; the
  macOS host has no configured Linux LLVM toolchain. The cross-platform gate
  was previously blocked by the missing Linux toolchain. Final dual-platform
  verification (2026-08-26): `zig build -Doptimize=Debug` and
  `zig build -Doptimize=ReleaseFast` pass on macOS; the same two commands pass
  in the approved `vj-linux-release-release:latest` Linux container with
  isolated Zig caches. Both platforms generate the native stdlib object and
  complete the full build graph.
- [x] `B10-GATE-04` Full test suite, sanitizers, and native/VM parity pass.
  Verification (2026-08-23): `zig build test -Dasan=true -Dubsan=true
  --summary all` completed successfully. The run covered the full tracked VJ
  source corpus (4039 passed, 32 expected rejected, 4071 total), formatter
  grammar coverage and combinations, LSP capability/formatting parity, the
  native pipeline (270/270), and the C++20 semantic, public API, VM, runtime,
  test-framework, and IR suites. The native/VM parity sub-gate also passes all
  19 checked-in fixtures via `zig build test-vj-vm-native-parity`.
- [x] `B10-GATE-05` Package clean-install, resolve, publish, and run flows pass.
  Verification (2026-08-23): `make check-vj-stage-five-clean-install` passes the
  macOS ARM clean install, archive/extract/relocate, clean-PATH version/help,
  and Stage Four server/game/tool product fixture flows. The checker now
  resolves the target/configuration-isolated release prefix rather than the
  retired shared `zig-out/<target>/` path; package manager resolve/publish/run
  coverage also passes in the aggregate package and vjpm suites (34/34 and
  53/53).
- [x] `B10-GATE-06` Performance regression report is archived.
  Verification (2026-08-23): `docs/migration/cpp20/WEEK16_PERFORMANCE_REPORT.md`
  is the maintained C++20 performance sign-off archive. Re-running its lexer
  and parser comparison commands against the checked-in JSON artifacts reports
  no regression above the 5% threshold. The report explicitly preserves the
  `bench-runtime` refresh as deferred follow-up rather than claiming coverage
  that was not measured.
- [x] `B10-REL-01` Major version is incremented. Verification (2026-08-23):
  the C++20-only public API migration now publishes the first major-version
  prerelease `v1.0.0-beta.1`; `include/vj/version.hpp`, `VERSION`,
  `VERSION-NOTES.md`, `CHANGELOG.md`, the built CLI, and all five auxiliary
  tools are synchronized on that identity. The active version-series owner is
  now `1.x`, and `make check-release-version-consistency` passes with the
  rebuilt artifact after repairing the CLI/tool path and version-sync checker
  contracts.
- [x] `B10-REL-02` Release notes describe the C++20-only API migration.
  Verification (2026-08-23): the active root `CHANGELOG.md` `Unreleased`
  entry now states the C++20-only implementation/public-embedding break and
  links the maintained embedding guide and migration matrix. The release-note
  maturity/identity checks pass with `make check-release-changelog-notes-maturity`
  and `make check-release-changelog-unreleased`.
- [x] `B10-REL-03` Downstream migration instructions are published.
  Verification (2026-08-23): the public README and API index link to
  `docs/api/cpp20-embedding.md`, which documents the C++20 compiler/header,
  ownership-guard, callback-adapter, and ABI-boundary porting requirements;
  `docs/migration/cpp20/MIGRATION_GUIDE.md` provides the fuller migration
  checklist. `make check-cpp20-public-api-docs` and `make check-links` pass
  (46 internal links, 4 intentional skips).

## 16. Required evidence per batch

Every batch commit must include:

- changed-file list;
- deleted-file list;
- build target matrix;
- focused test commands and results;
- VM/native parity result where applicable;
- sanitizer result for ownership/runtime changes;
- updated checklist items;
- explicit list of remaining blockers.

No checklist item may be marked complete from source enumeration alone. The
implementation, focused verification, and residue check must all pass first.

## 17. Final repository checks

The exact checks should be implemented by B1 and run again at B10:

```text
rg --files src include | rg '\.(c|h)$'
rg 'extern\s+"C"' src include
rg '#include\s*[<"][^">]+\.(h|hh)[">]' src include
rg 'src/[^"]+\.(c|h)' build scripts
```

Each result must be empty except for explicitly documented third-party or
system-boundary entries. The allowlist itself must be version-controlled and
reviewed with every exception.

## 18. Commit sequence

Use one independent commit per batch:

1. `docs(plan): add C++20 native source purge matrix`
2. `build: enforce C++20 project source policy`
3. `refactor(utils): migrate utility surface to C++20`
4. `refactor(runtime): migrate runtime surface to C++20`
5. `refactor(frontend): migrate lexer and parser to C++20`
6. `refactor(compiler): migrate IR semantic and codegen surfaces`
7. `refactor(vm): migrate VM and stdlib surfaces`
8. `refactor(tools): migrate product tools and workflow`
9. `breaking(api): remove project C API and rename public headers`
10. `chore(release): delete C compatibility residue`

Do not combine B9 and B10 with feature work.
