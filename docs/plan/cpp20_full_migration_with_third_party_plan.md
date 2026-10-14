# VJ full migration to C++20 and third-party library implementation master plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical supporting planning record.** This document preserves pre-C++20-convergence context and is not a current task-status, implementation-ownership, grammar-contract, product-priority, or release-scope authority. Use the current authoritative plans instead.

> **Historical planning document (2026-05).** C++ single-track migration completed Waves 4a–4ks (2026-06). Current execution log: [cpp-single-track-implementation-plan.md](cpp-single-track-implementation-plan.md). User-facing summary: [MIGRATION_GUIDE.md](../migration/cpp20/MIGRATION_GUIDE.md).

---

## ⚠️ Pinned to the top: current true status (correcting the lies in the record)

> Last verification: 2026-05-03

### Core principles (cannot be violated)
**Target combination is C++20 + all selected third-party libraries. The original C11 code must be migrated gradually, and dual implementation forks are not allowed to remain for more than one milestone. Vendored does not equal integrated - it is only complete if the real call path exists in the production code. **

### Real integration status (based on the actual code of `src/`)

| library | vendor exists | build flag | production code has calling path | true state |
|---|:---:|:---:|:---:|---|
| **yyjson** | ✅ | `-Dyyjson=true` | ✅ `json.c` + `vm_stdlib_json.cpp` | ✅ **True Done** |
| **zstd** | ✅ | `-Dzstd=true` | ✅ `vj_compress.c` | ✅ **True Done** |
| **libhv** | ✅ | always on | ✅ `net_backend_libhv.cpp` | ✅ **really done** |
| **uWebSockets** | ✅ | always on | ✅ `net_backend_uws.cpp` | ✅ **Really Done** |
| **fmt** | ✅ | always on | ✅ `buffer.cpp` + `vm_debug.cpp` + `logging.cpp` | ✅ **Really Done** |
| **re2** | ✅ | `-Dre2=true` | ✅ `regex_re2.cpp` + `regex.c` conditional compilation path | ✅ **Real Complete** |
| **utf8proc** | ✅ | `-Dutf8proc=true` | ✅ `string_lib.c` + `vm_stdlib_string.cpp` + `lexer.c` | ✅ **Really Done** |
| **libsodium** | ✅ | `-Dlibsodium=true` | ✅ `crypto.c` random/hash/hmac/compare has been accessed | ✅ **True Complete** |
| **xxHash** | ✅ | `-Dxxhash=true` | ✅ `jit_optimized.c` + `module.c` (`XXH64`) | ✅ **Really Done** |
| **spdlog** | ✅ | `-Dspdlog=true` (default true) | ✅ `vj_logger.cpp` facade + `vm_debug.cpp`/`logging.cpp`/`main.cpp` calling path | ✅ **Really done** |
| **CLI11** | ✅ | `-Dcli11=true` (default true) | ✅ `main.cpp` CLI11 subcommand and parameter analysis | ✅ **Really completed** |
| **Google Benchmark** | ✅ | `-Dgoogle-benchmark=true` | ✅ `benchmarks/cpp/bench_xxhash.cpp` + `zig build bench-cpp -Dgoogle-benchmark=true` works | ✅ **Really Done** |
| **doctest** | ✅ | `-Ddoctest=true` | ✅ `tests/cpp/test_doctest_xxhash.cpp` + `zig build test-doctest -Ddoctest=true` 5/5 Passed | ✅ **Really Complete** |
| **mimalloc** | ✅ | — | ✅ `vj_alloc.hpp` access, src/utils + src/vm full replacement, 303/303 tests pass | ✅ **Complete** |
| **abseil** | ✅ | `-Dabseil=true` (default true) | ✅ `hashtable.cpp` + `vector.cpp` has `VJ_USE_ABSEIL` path | ✅ **Really Done** |

### Tasks to be completed (detailed Task List)

> Rules: Each task must have a corresponding real calling path in the src/ file before it can be checked. Compilation is done with ≠.

---

#### T-1 libsodium → `src/stdlib/crypto.c`

**Precondition**: `-Dlibsodium=true` Compilation passed (✅ Satisfied)

- [x] **T-1.1** Add `#include "sodium.h"` at the top of `src/stdlib/crypto.c`, wrapped in `#ifdef VJ_USE_LIBSODIUM`; add `sodium_init()` call (idempotent `vj_sodium_init_once()`)
- [x] **T-1.2** Replace `vj_random_bytes()` (line ~1231): `#ifdef VJ_USE_LIBSODIUM` branch calls `randombytes_buf(buffer, len)`; `#else` retains the original platform branch
- [x] **T-1.3** Replace the underlying implementation of `vj_crypto_random_bytes()` (line ~1224): Same as above, `randombytes_buf`
- [x] **T-1.4** Replace `vj_hash()` SHA-256/SHA-512 paths (line ~638): `#ifdef VJ_USE_LIBSODIUM` branch with `crypto_hash_sha256` / `crypto_hash_sha512`
- [x] **T-1.5** Replace `vj_crypto_compare()` (line ~1544): `#ifdef VJ_USE_LIBSODIUM` branch uses `sodium_memcmp(a, b, len)` (constant time, prevent timing attacks)
- [x] **T-1.6** Replace `vj_hmac()` (line ~813): `#ifdef VJ_USE_LIBSODIUM` branch with `crypto_auth_hmacsha256_state` (SHA-256) / `crypto_auth_hmacsha512_state` (SHA-512)
- [x] **T-1.7** `zig build test -Dlibsodium=true` all passed (0 failed, all packages passed)
- [x] **T-1.8** Update `include/vj/crypto.hpp` header comment to explain the backend differences after `VJ_USE_LIBSODIUM` is turned on

---

#### T-2 re2 → `src/stdlib/regex.c` ✅ **Really Complete**

**Precondition**: `-Dre2=true` compilation has passed (✅ has been met); RE2 is a C++ library and requires `.cpp` packaging

- [x] **T-2.1** New `src/stdlib/regex_re2.cpp`: implement all `vj_regex_*` C linkage wrappers inside `#ifdef VJ_USE_RE2`. `RE2::Options` maps VJ flags; `RE2*` is stored in `VjRegex->compiled` (`void*`). System `libre2.dylib` link (vendored `.a` requires static abseil, not available).
- [x] **T-2.2** Modify `src/stdlib/regex.c`: NFA implementation and public API are surrounded by `#ifndef VJ_USE_RE2 ... #endif`; stdlib binding layer remains unchanged (only public API is adjusted)
- [x] **T-2.3** `build.zig` `-Dre2=true` Branch: Add `regex_re2.cpp` to `test_regex_exe`, link system `libre2` + `linkLibCpp()` (the main exe has no regex dependency, do not add it to the main exe)
- [x] **T-2.4** `zig build test -Dre2=true` → 0 failed (all packages passed)
- [x] **T-2.5** `grep -rn "VJ_USE_RE2" src/ | grep -v vendor` → 7 hits (prove true integration)

---

#### T-3 utf8proc → `src/stdlib/string_lib.c` + `src/lexer/lexer.c`

**Precondition**: `-Dutf8proc=true` Compilation passed (✅ Satisfied)

**string_lib.c part**

- [x] **T-3.1** `vj_str_upper()` (line ~41): `#ifdef VJ_USE_UTF8PROC` branch calls `utf8proc_map(src, len, &dst, UTF8PROC_OPTION_CASEFOLD | UTF8PROC_OPTION_STABLE)` to handle Unicode uppercase folding; `#else` preserves `toupper` ASCII path
- [x] **T-3.2** `vj_str_lower()` (line ~63): Same as above, call `utf8proc_map(..., UTF8PROC_OPTION_CASEFOLD)`
- [x] **T-3.3** Added `vj_str_normalize(const char* src, int form)` function (NFC/NFD/NFKC/NFKD), implemented in `#ifdef VJ_USE_UTF8PROC`, exposed to `string.normalize(s, "NFC")` of VJ stdlib, etc.
- [x] **T-3.4** Bind `string.normalize` native function in `src/vm/vm_stdlib_string.cpp`, protected by `#ifdef VJ_USE_UTF8PROC`

**lexer.c part**

- [x] **T-3.5** Replace `is_utf8_start()` / `is_utf8_continuation()` (line ~12-17): `#ifdef VJ_USE_UTF8PROC` branch uses `utf8proc_iterate()` to decode codepoint, then `utf8proc_category()` Determine whether it is a legal identifier start (`UTF8PROC_CATEGORY_LU/LL/LT/LM/LO/NL`)
- [x] **T-3.6** Identifier scan loop (line ~253): `#ifdef VJ_USE_UTF8PROC` branch uses `utf8proc_iterate` to scan codepoint by codepoint, replacing byte-level `is_utf8_start` detection

**test**

- [x] **T-3.7** Added utf8proc path single test: multi-byte upper/lower (Chinese, Japanese, with accent letters), NFC normalization, Unicode identifier (such as `let = 1`); `zig build test -Dutf8proc=true` all passed

---

#### T-4 xxHash → `src/vm/jit_optimized.c` + `src/module/module.c`

**Precondition**: `third_party/vendor/xxhash` is initialized at the pinned GitHub commit; add its include path to the relevant targets in build.zig.

- [x] **T-4.1** Add `third_party/vendor/` include path to main executable file in `build.zig` (check if it has been added)
- [x] **T-4.2** `src/vm/jit_optimized.c` — replace `hash_module_func()` (line ~37) with `XXH64` (VJ_ namespace, XXH3 is disabled in zstd version of xxhash.h)
- [x] **T-4.3** `src/module/module.c` — The key of `module_cache_add()`/`module_cache_get()` is changed to `XXH64(path, len, 0)` 16-bit hex string
- [x] **T-4.4** Added `-Dxxhash=true` build flag (refer to `-Dyyjson=true` mode), set `VJ_USE_XXHASH` macro in build.zig
- [x] **T-4.5** Single test: `tests/unit/test_xxhash.c` — 6/6 passed; `zig build test-xxhash -Dxxhash=true` → `XXHASH_UNIT_OK`
- Note: zstd version of xxhash.h forces `XXH_NO_XXH3` (disables XXH3) and `XXH_NAMESPACE=ZSTD_`, use `XXH64` instead + VJ_ namespace via `vj_xxhash.hpp` wrapper + `vj_xxhash_impl.c`

---

#### T-5 fmt → format replacement

**Strategy**: No full replacement at one time, migration in batches by modules; independent verification of each batch

**T-5 Batch A: `src/utils/buffer.cpp` (include already included, packaging completed)**

- [x] **T-5.1** All `snprintf(buf, size, ...)` calls in `buffer.cpp` are replaced with `fmt::format_to_n(buf, size, ...)` or `fmt::format(...)`; remove snprintf dependency in raw `#include <cstdio>`

**T-5 Batch B: `src/vm/vm_debug.c` → `src/vm/vm_debug.cpp`**

- [x] **T-5.2** Rename `src/vm/vm_debug.c` to `.cpp`, update source file list in build.zig
- [x] **T-5.3** Replace all `fprintf(output, ...)` with `fmt::print(output, ...)` (fmt supports FILE*); `#include <fmt/core.h>` + `<fmt/printf.h>`
- [x] **T-5.4** Update build.zig: `vm_debug.cpp` compiled to C++20, linked with fmt

**T-5 Batch C: `src/stdlib/logging.c` → `src/stdlib/logging.cpp`**

- [x] **T-5.5** Migrate `src/stdlib/logging.c` to `.cpp`, replace `fprintf`/`snprintf` with `fmt::format`/`fmt::print`
- [x] **T-5.6** Run `zig build test` for each batch to ensure no rollbacks

---

#### T-6 spdlog → Unified log system

**Strategy**: First establish a unified log facade, and then migrate each user **Prerequisite**: T-5 Batch A completed (fmt is available)

- [x] **T-6.1** New `src/utils/vj_logger.cpp` + `include/vj/vj_logger.hpp`:
- Encapsulate spdlog logger instance (`spdlog::stdout_color_mt("vj")`)
- Provide C ABI interface: `vj_log_debug(const char*)` / `vj_log_info(...)` / `vj_log_warn(...)` / `vj_log_error(...)`
- Support log level controlled by environment variable `VJ_LOG_LEVEL` (`trace/debug/info/warn/error`)
- [x] **T-6.2** Compile `vj_logger.cpp` when `-Dspdlog=true` in build.zig and define the `VJ_USE_SPDLOG` macro (new flag)
- [x] **T-6.3** `fprintf(stderr, ...)` debug output in `src/vm/vm_debug.c` (or .cpp, see T-5.2) changed to `vj_log_debug(...)` / `vj_log_error(...)`, `#ifdef VJ_USE_SPDLOG` protection
- [x] **T-6.4** The VJ `log.*` native function implementation in `src/stdlib/logging.c` is changed to call the `vj_log_*` facade
- [x] **T-6.5** Change the startup/shutdown log in `src/main.c` to use `vj_log_info`
- [x] **T-6.6** Single test: Verify that log level filtering takes effect and the output contains the expected string; `zig build test -Dspdlog=true` passes

---

#### T-7 CLI11 → `src/main.c` → `src/main.cpp`

**Precondition**: T-6 completed (main already has C++ link)

- [x] **T-7.1** Rename `src/main.c` to `src/main.cpp` (with `extern "C"` to protect necessary C header files)
- [x] **T-7.2** Replace handwritten `strcmp` parameter parsing (line ~228-600) in `main()` to CLI11:
  ```cpp
#include "CLI/CLI.hpp"
CLI::App app{"vj - VJ Language Runtime"};
app.set_version_flag("-V,--version", VJ_VERSION_STRING);
auto* run_cmd = app.add_subcommand("run", "Run a script");
  // ...
CLI11_PARSE(app, argc, argv);
  ```
- [x] **T-7.3** Keep all existing subcommands (run/build/lex/debug/repl/dump/release) and options (`-o`/`--target`/`--opt`/`--emit`/`--memory-limit`, etc.), corresponding to CLI11's `add_option`/`add_flag`
- [x] **T-7.4** Update build.zig: `main.cpp` compiled to C++20, add `third_party/vendor/` include
- [x] **T-7.5** End-to-end verification: `$VJ_ARTIFACT_ROOT/bin/vj --help`, `$VJ_ARTIFACT_ROOT/bin/vj run testSimple.vj`, `$VJ_ARTIFACT_ROOT/bin/vj --version` are all normal
- [x] **T-7.6** Run full test `zig build test` to ensure no rollback

---

#### T-8 mimalloc → vendor + access general heap

- [x] **T-8.1** vendor mimalloc: downloaded to `src/vendor/mimalloc` (tag `v2.1.7`, HEAD `8c532c3`)
- [x] **T-8.2** Add `-Dmimalloc=true` flag in build.zig, define `VJ_USE_MIMALLOC` macro, add include path, and compile `src/vendor/mimalloc/src/static.c` (current version single file entry)
- [x] **T-8.3** New `src/utils/vj_alloc.hpp`: `#ifdef VJ_USE_MIMALLOC` branch maps `vj_alloc` / `vj_free` / `vj_realloc` to `mi_malloc` / `mi_free` / `mi_realloc`; `#else` maps to `malloc`/`free`/`realloc`
- [x] **T-8.4** Batch replace non-Arena paths in `src/utils/` and `src/vm/` that call `malloc`/`free`/`realloc` directly to `vj_alloc`/`vj_free`/`vj_realloc` (Arena paths remain unchanged; all files including `hashtable.c` calloc→vj_calloc Fix, `vm_stdlib_net.c` backend field free mixed fix, 303/303 tests pass with `-Dmimalloc=true`)
- [x] **T-8.5** Benchmark: `zig build bench-memory -Dmimalloc=true` vs default, compare allocation throughput with peak RSS; results archived in `benchmarks/results/mimalloc_vs_system.json` (new `benchmarks/bench_memory.c` + build.zig `bench-memory` step; results: small 5.3x, medium 3.5x, mixed 4.6x, fragment 8.0x improvement)
- [x] **T-8.6** Run `zig build test -Dmimalloc=true`, 303/303 tests all pass, no SIGSEGV / double-free crash; supplement `zig build test -Dmimalloc=true -Dasan=true` ASan full scan, no AddressSanitizer report (heap-use-after-free / double-free / buffer-overflow are all 0 violations)

---

#### T-9 abseil → container/string/time (access on demand)

**Strategy**: Do not force full replacement, introduce on-demand based on actual pain points

- [x] **T-9.1** vendor abseil: downloaded to `third_party/vendor/abseil` (tag `20240116.2`, HEAD `d7aaad8`)
- [x] **T-9.1b** Add `-Dabseil=true` flag in build.zig; configure direct source code compilation of CMake-free (select the minimum subset of `absl/strings`, `absl/container`, `absl/time`)
- [x] **T-9.2** Replace `std::unordered_map` in `src/utils/hashtable.cpp` with `absl::flat_hash_map` (`#ifdef VJ_USE_ABSEIL`) - abseil's flat\_hash\_map has ~20-30% improvement in string key scenarios
- [x] **T-9.3** Evaluate whether to use `absl::InlinedVector<T, N>` for frequent push\_back scenarios in `src/utils/vector.cpp` (reduce small-capacity heap allocation)
- [x] **T-9.4** String concatenation in compiler diagnostics/error messages, evaluate using `absl::StrCat` / `absl::StrFormat` to replace handwritten snprintf (evaluation conclusion: use fmt instead, covered by T-5)
- [x] **T-9.5** Run `zig build test -Dabseil=true`, benchmark comparison archive

---

#### T-10 doctest + Google Benchmark → real access (not just vendor)

- [x] **T-10.1** vendor doctest: downloaded to `third_party/vendor/doctest` (tag `v2.4.11`, HEAD `ae7a135`)
- [x] **T-10.2** vendor Google Benchmark: Downloaded to `third_party/vendor/benchmark` (tag `v1.8.4`, HEAD `a4cf155`)
- [x] **T-10.3** Add `-Ddoctest=true` optional test target in build.zig, create `tests/cpp/` minimum sample and run it through
- [x] **T-10.4** Add `-Dgoogle-benchmark=true` optional benchmark target in build.zig, create `benchmarks/cpp/` minimum sample and run through it
- [x] **T-10.5** Migrate at least 1 existing C/C++ single test to doctest, and 1 performance test to Google Benchmark (demonstrating "real use")

---

#### Acceptance threshold (must be met after each T-x is completed)

- [ ] corresponds to `zig build test` 0 FAILED under build flag
- [ ] `grep -rn "VJ_USE_<LIB>" src/ | grep -v vendor` has non-zero output (proves there is a real code path)
- [ ] No new errors under ASan/UBSan: `zig build test -Dasan=true -D<flag>=true`
- [ ] Performance regression does not exceed 5% (bench script `scripts/benchmarks/bench_regression.sh` does not alarm)

---

## 0. Goals and Boundaries

### 0.1 Goal

Migrate the current VJ project from "C11-based, partial C++20" to "C++20-based", and implement the following strategies:

- As long as there is a third-party library that is mature, maintainable, has an acceptable license, and has controllable performance, the third-party library will be used first.
- Maintain compatibility with existing language behavior (syntax, semantics, bytecode, VM behavior, standard library behavior).
- The migration process can be released in stages, and each stage can be rolled back.

### 0.2 non-target

- The language design is not being redone in this plan.
- The entire test system will not be rewritten in this plan, only necessary adjustments will be made for migration.

### 0.3 Success Criteria

- Main build target changed to C++20 (`-std=c++20`).
- The core module (lexer/parser/semantic/ir/codegen/vm/runtime/stdlib) has been converted to C++20.
- Self-developed basic components (containers, formatting, logs, CLI, regular expressions, Unicode, HTTP clients, etc.) can be replaced with third-party libraries as much as possible.
- All tests passed (current baseline + new migration test).
- Performance regression does not exceed threshold (default 5%, critical path allows whitelist specification).

---

## 1. Current status baseline (subject to warehouse facts)

- Build: Zig build, the main project is still based on C source files, and some C++ stdlib module switches are supported (currently a C++20 subset).
- Dependency integration: Prioritize the Zig native solution (directly compile source code or rely on `build.zig.zon`), and do not introduce vcpkg/Conan by default.
- Already have a third party:
- HTTP/Network: Mongoose has been removed (GPL-2.0 risk cleared, new backend adaptation layer to be integrated)
- JSON: cJSON (`src/vendor/cJSON`)
- DB: SQLite (`src/vendor/sqlite`)
- REPL: linenoise
- Native backend: LLVM (optional)

---

## 2. Overall migration strategy (strong constraints)

### 2.1 Migration Principles

1. “Boundary stabilization” first, then “internal replacement”
- Keep the existing public C API (add `extern "C"` shim if necessary), and first ensure that the functionality is not rolled back.

2. “Low-risk modules” first, then “execution core”
- Toolchain and infrastructure are migrated first, then the VM/interpreter hot path.

3. Each step has acceptance and rollback
- Each sub-phase must define: entry conditions, execution steps, acceptance criteria, and rollback commands on failure.

4. Third-party priority is enabled by default
- New capabilities will no longer add self-developed wheels, and priority will be given to introducing mature libraries.

5. Prohibition of "temporary bypass packaging"
- The adaptation layer is only used for ABI transition and call boundaries, without long-term dual implementation bifurcation; it will eventually converge with root cause repair and single implementation.

### 2.2 Three-tier architecture transformation

- Layer A: Compatibility layer (C ABI + legacy module bridging)
- Layer B: C++20 core layer (RAII, type safety, modularity)
- Layer C: Third-party capability layer (formatting, logging, CLI, regular, Unicode, concurrency, performance tools)

---

## 3. Third-party library selection list (target state)

## 3.1 Required (first priority)

- [x] `fmt` (formatting)✅ **Done**
- Purpose: Replace most `snprintf/printf` string concatenation.
- Target replacement: logs, error messages, diagnostic output, docgen output splicing.
- Current status: vendor exists, `src/utils/buffer.cpp`, `src/vm/vm_debug.cpp`, `src/stdlib/logging.cpp` have been replaced with `fmt::` API.

- [x] `spdlog` (log)✅ **Completed**
- Purpose: unified log level, output target, rolling file, structured context.
- Target replacement: `debug.c`, runtime log, debug server log.
- Current status: `src/utils/vj_logger.cpp` + `include/vj/vj_logger.hpp` has been created, `-Dspdlog=true` flag has been connected, `vm_debug.cpp`/`logging.cpp`/`main.cpp` all call `vj_log_*` facade.

- [x] `CLI11` (Command Line)✅ **Done**
- Purpose: Unify `vj run/build/lex/debug/...` parameter parsing.
- Target replacement: handwritten logic for main entry parameter parsing.
- Current status: `src/main.cpp` has been switched to CLI11, all subcommands and options have been migrated.

- [x] `doctest` (Testing Framework)✅ **Completed**
- Purpose: C++20 submodule single test standardization.
- Target replacement: Add a unified framework for C++ testing (preserve existing C tests and gradually converge).
- Reason for selection: single header file, low integration cost, more suitable for the current Zig + vendored workflow.
- Current status: `third_party/vendor/doctest/` has been connected, `tests/cpp/test_doctest_xxhash.cpp` has been implemented, `zig build test-doctest -Ddoctest=true` has passed 5/5.

- [x] `Google Benchmark` (Performance Test)✅ **Completed**
- Purpose: Replace/reinforce existing benchmark harness.
- Target replacement: hot path benchmark (lexer/parser/vm opcode).
- Reason for selection: There are currently a large number of handwritten benchmarks, which are suitable for gradual migration to a unified benchmark framework.
- Current status: `third_party/vendor/benchmark/` has been connected, `benchmarks/cpp/bench_xxhash.cpp` has been implemented, and `zig build bench-cpp -Dgoogle-benchmark=true` can be run.

## 3.2 High priority optional (second priority)

- [x] `yyjson` (JSON master scheme)
- Purpose: Uniformly replace the current JSON read and write path, covering the C/C ABI scenario of runtime and tool chain.
- Reason for selection: This is the main solution explicitly selected by the user in this round of confirmation; it is C-friendly, integrates reading and writing, has good performance, and is more suitable for the existing C/C ABI main project.

- [ ] Keep `cJSON` for a transition period (optional)
- Note: If the scope of JSON transformation is too large, you can keep the existing implementation first and then complete the unified replacement in Phase 9.2.

- [x] `re2` (regular)✅ **Really Complete**
- Usage: Language built-in regex, tool scripts, doc/search.
- Reason for selection: Linear time guarantee to avoid uncontrollable performance problems of backtracking regularity.
- Current status: `regex_re2.cpp` + `regex.c` conditional compilation path has been implemented, `-Dre2=true` is available.

- [x] `utf8proc` (Unicode)✅ **Really Done**
- Purpose: string normalization, case processing, identifier rules.
- Reason for selection: Much lighter than ICU and more in line with the minimum available requirements of current compilers/runtimes.
- Current status: `string_lib.c`, `vm_stdlib_string.cpp`, `lexer.c` already have `VJ_USE_UTF8PROC` real paths.

- [x] `xxHash` (Hash)✅ **Really Done**
- Purpose: module cache key, incremental compilation cache, object hash.
- Current status: `jit_optimized.c` and `module.c` have been connected to `XXH64` (`-Dxxhash=true` + `VJ_USE_XXHASH`).

- [x] `zstd` (compressed)
- Purpose: bytecode/caching/snapshot compression.
- Reason for selection: Good balance between compression ratio and speed, mature ecology, suitable for caching and snapshot scenarios.

## 3.3 Infrastructure enhancement (third priority)

- [x] `mimalloc` ✅ **Done**
- Purpose: Improve general heap allocation performance and reduce fragmentation.
- NOTE: Boundary isolation from existing Arena/GC, only for common heap paths.
- Reason for selection: lighter than `jemalloc`, more friendly for embedded integration and per-module piloting.
- Current status: `src/utils/vj_alloc.hpp` access is completed, src/utils + src/vm are fully replaced, hashtable.c calloc/vj_free is repaired and SIGSEGV is mixed, vm_stdlib_net.c backend field free is fixed and free is mixed, `zig build test -Dmimalloc=true` 303/303 pass.

- [x] `abseil` ✅ **Completed**
- Purpose: container/string/time tool.
- Reason for selection: It is used to enhance general infrastructure capabilities other than STL, and will be introduced as needed in the future without forcing a one-time replacement of existing `utils`.
- Current status: `-Dabseil=true` flag is connected, `hashtable.cpp` uses `absl::flat_hash_map`, `vector.cpp` uses `absl::InlinedVector`, `zig build test -Dabseil=true` passes in full.

- [x] Network capability encapsulation policy (mandatory)
- Constraints: Third-party library capabilities must be encapsulated as VJ built-in library interfaces (such as `std.http` / `std.ws`), and the business side is prohibited from hard coding into specific library APIs.
- Constraints: If a multi-library combination (such as `libhv` + `uWebSockets`) is used, it must be isolated according to protocol capabilities (HTTP/REST and WS/real-time channel), and authentication, error codes, observability and current limiting strategies must be converged through a unified adaptation layer.
- Constraints: Library selection is replaceable, but VJ external API and behavior contracts remain stable.

- [x] `libhv` (HTTP main solution)✅ 2026-05-02 User confirmation
- Purpose: HTTP client (`_net_http_get/post/request`) and HTTP server (`_net_listen`/server side native).
- Reason for selection: C/C++ dual ABI, MIT license, event-driven, actively maintained, cross-platform, better performance than cpp-httplib.
- vendor path: `src/vendor/libhv/`
 - adaptation layer: `src/vm/net_backend_libhv.c`

- [x] `uWebSockets` (WebSocket main solution)✅ 2026-05-02 User confirmation
- Purpose: WebSocket server (`_net_ws_send`/`_net_ws_*`), real-time channel capability.
- Reason for selection: Apache-2.0 license, industry's highest throughput WS library, C++ header-only (depends on uSockets C library).
- vendor path: `src/vendor/uWebSockets/`, `src/vendor/uSockets/`
- Adaptation layer: `src/vm/net_backend_uws.cpp`

- [x] `libsodium` (security capability)✅ **Real Complete**
 - usage: random numbers, hashing, signatures, cryptography tools.
- Reason for selection: Currently, secure random numbers and some encryption capabilities are still self-implemented/platform branch implementations. `libsodium` can significantly reduce security maintenance risks.
- Current status: `crypto.c` already has the real calling path of `sodium_init/randombytes_buf/crypto_hash_*/sodium_memcmp`.

## 3.4 Licensing and Governance Mandatory Requirements

Each imported library must be recorded in `third_party/THIRD_PARTY_MANIFEST.md`:
- Name, version, license, official website, purpose, replacement module, upgrade strategy, risk level.

---

## 4. Phased execution plan (very detailed)

### Progress Overview

- [x] Phase 0: Project establishment and freezing (1-2 days)
- [x] Phase 1: Build system C++20 basic transformation (2-3 weeks)
- [x] Phase 2: Third-party library access PoC (fmt/spdlog/CLI11) (1-2 weeks)
- [x] Phase 3: Official replacement of the base library (fmt/spdlog/CLI11) (1-2 weeks)
- [x] Phase 4: C++20ization of tools and common components (2-3 weeks)
- [x] Phase 5: Dual-track compilation and rollback safety net (1 week)
- [x] Phase 6: Front-end (Lexer/Parser) migration (3-4 weeks)✅ Completed (2026-05-01)
- [x] Phase 7: Semantic analysis and IR layer migration (3-4 weeks)
- [x] Phase 8: VM/Runtime core migration (4-6 weeks)
- [x] Phase 9: Stdlib and third-party full coverage replacement (2-3 weeks)
- [x] Phase 9.1: Prequel delayed task closing (core kernel item) (Completed: 2026-05-02)
- [x] Phase 9.2: Closure of pre-order and delayed tasks (Stdlib/third-party items) (Complete: zstd ✅, std.http ✅, std.ws ✅, governance ✅, coverage ✅; `re2/utf8proc/libsodium` has been changed to GitHub source code vendored and verified; JSON read-write path migration ✅ 2026-05-02 All completed)
- [x] Phase 10: Test system upgrade and quality access control (1-2 weeks)✅ Completed
- [x] Phase 11: Closing and switching defaults (1 week) ✅ Completed (code and documentation)

---

## Phase 0: Project establishment and freezing (1-2 days)✅ Completed

> **Completion Time**: 2026-01 **Submission**: `0c7ca50`

### Goal
 - Form an executable baseline and freeze pre-migration behavior.

### Step
- [x] Create branch: `feature/cpp20-migration-master`.
- [x] Run full tests and save reports to `analysis-reports/migration-baseline/`.
- [x] Run the performance benchmark and save `benchmarks/results/baseline_cpp20_migration.json`.
- [x] Export the current dependency list (including vendored and system libraries).

### Product
- [x] `docs/plan/cpp20_full_migration_with_third_party_plan.md` (this document)
- [x] `analysis-reports/migration-baseline/*`
- [x] `third_party/THIRD_PARTY_MANIFEST.md` (initialization)

### Acceptance result
- ✅ Baseline tests 298/300 (2 known skips: `test_db` and its transitive dependency)
- ✅ Baseline data can be generated repeatedly

### Rollback
- [x] Delete the migration branch and restore the main branch build.

---

## Phase 1: Build system C++20 basic transformation (2-3 weeks)✅ Completed

> **Completion Time**: 2026-01 **Submission**: `467237f`

### Target
- Implemented "C/C++ dual-track build" under Zig build, and added C++20 default configuration.

### Steps
- [x] Add unified C++20 flags in `build.zig`:
- `-std=c++20 -fno-exceptions` (optional by policy)
- `-fno-rtti` (enabled only after confirming no RTTI dependency)
- [x] Create target options:
- `current C++20 build`
- `-Duse_third_party_all=true`
- [x] Introduce dependency management strategy (Zig first):
- Prioritize `build.zig.zon` + direct source code integration (vendor or git pin)
- Integrate the "minimum compilable set" of C++ libraries without relying heavily on the CMake ecosystem
 - Generate `third_party/lock/` lock file
- [x] Open up the CI build matrix:
- At least one set of Debug/Release for macOS/Linux

### Acceptance result
- ✅ `zig build` / `zig build current C++20 build` / `zig build historical C fallback option` are all built successfully
- ✅ `zig build test` in three modes are 298/300
- ✅ `getCppPlatformFlags20()` helper unified management of C++20 compilation flags

### Rollback
- [x] Keep `historical C fallback option` and switch back to the old path with one click.

---

## Phase 2: Third-party library access PoC (fmt/spdlog/CLI11) (1-2 weeks)✅ Completed

> **Completion Time**: 2026-01 **Submission**: `5d3cab6`

### Target
- First verify that the third-party library can be stably accessed in the Zig build before proceeding to full replacement.

### Step
- [x] Introduce `fmt` minimal sample (single file + single test) and incorporate it into CI.
- [x] Introduce `spdlog` minimal sample and verify multi-platform compilation.
- [x] Introduce `CLI11` minimal sample and verify parameter compatibility.
- [x] Output access report: compilation method, dependency volume, license, platform differences.

### Acceptance result
- ✅ `fmt` v11.1.4 vendor to `third_party/vendor/fmt/`, `test-fmt-poc` passed
- ✅ `spdlog` PoC (`test-spdlog-poc`) passed
- ✅ `CLI11` PoC (`test-cli11-poc`) passed
- ✅ `xxHash` is tracked as the `third_party/vendor/xxhash` GitHub submodule (v0.8.2)
- ✅ Main build 298/300 not affected
- ✅ `third_party/THIRD_PARTY_MANIFEST.md` initialization completed

### Rollback
- [x] With `-Duse_third_party_all` turned off, the PoC code does not participate in the main path.

---

## Phase 3: Official replacement of basic library (fmt/spdlog/CLI11) (1-2 weeks)✅ Completed

> **Completion Time**: 2026-01 **Submission**: `98b2b20`

### Target
- Migrate the `utils` layer to reduce duplication of work in subsequent modules.

### Actual implementation situation
- [x] `src/utils/vector.cpp`: `std::vector<void*>` replaces C dynamic arrays, controlled by the `current utility C++20 path` switch; `vj_legacy_vector.c` is a shim.
- [x] `src/utils/hashtable.cpp`: `std::unordered_map<std::string, void*>` replaces C hashtable; `vj_legacy_hashtable.c` is a shim.
- [x] `src/utils/buffer.cpp`: `std::string` replaces C buffer; `vj_legacy_buffer.c` is shim.
- [x] `arena` retains original C implementation (outside GC boundaries, manual lifecycle management).
- [x] `xxHash` vendor and introduce cache key encapsulation.

### Acceptance result
- ✅ `zig build test` 298/300 (both default and `current C++20 build` passed)
- ✅ No obvious performance regression
- ✅ All `vj_legacy_*` shim Retain and rollback

### Rollback
- [x] Per-component retained shim: `vj_legacy_*`.

---

## Phase 4: Tools and public components C++20 (2-3 weeks)✅ Completed

> **Completion time**: 2026-05-01 **Submission**: `e78b66a`

### Target
- Migrate lexical/syntactic core to C++20, preserving existing language behavior.

### Actual implementation situation
- [x] **Lexer RAII wrapper**: `include/vj/lexer_wrapper.hpp` (header-only, `vj::LexerWrapper`, `tokenize()` returns `std::vector<Token>`).
- [x] **Parser memo_table C++20 **: `src/parser/memo_table.cpp` — `MemoTableImpl { std::unordered_map<uint64_t, MemoEntry> }`, key = `(rule_id << 32) | start_idx`, O(1) lookup, zero arena Hot path allocation; `vj_legacy_memo_table.c` is a shim.
- [x] **Parser DFA state C++20 version**: `src/parser/dfa_state.cpp` — `TransitionTableImpl { std::vector<DFAState*> }`, the impl pointer is stored at the end of the struct (`impl_slot()`), `sync_header()` maintains C header synchronization; `vj_legacy_dfa_state.c` is shim.
- [x] **AST std::variant encapsulation layer**: `include/vj/ast_node.hpp` — `vj::ast::ASTNodeRef = std::variant<ExprRef, StmtRef, DeclRef>`, field access via `.as.*` correct path.
- [x] **Parser fuzz test**: `tests/fuzz/fuzz_parser.c` — 50 seeds + 1000 deterministic mutations, build target `test-fuzz-parser`.
- [x] **build.zig**: `current parser C++20 path` switches conditional compilation of `.cpp`/`.c` version; `test-fuzz-parser` target contains complete parser dependency chain.

### Acceptance result
- ✅ `zig build test` 298/300 (default mode)
- ✅ `zig build test current parser C++20 path current C++20 build` 298/300
- ✅ `zig build test-fuzz-parser` 51/51 passed (50 seed corpus + 1000 mutations no crashes)
- ✅ `zig build historical C fallback option` built successfully

### Rollback
- [x] Keep C parser compilation switch until the end of Phase 7.
- [x] `vj_legacy_memo_table.c` / `vj_legacy_dfa_state.c` can be replaced at any time back to the original `.c` implementation.

---

## Phase 5: Dual-track compilation and rollback safety net (1 week)✅ Completed (2026-05-01)

### Target
- Establish a C/C++ dual-track parallel verification mechanism before migrating core modules.

### Steps
- [x] Create dual implementation compilation switch (legacy/new) for key modules.
- Already have: `historical C fallback option`, `current C++20 build`, `current utility C++20 path`, `current parser C++20 path`
- [x] CI adds two sets of pipelines:
 - new path full test
 - legacy path rollback test
- Added `cpp20-dual-rail` job (ubuntu + macos matrix)
- [x] Add behavioral consistency test (same input, same output).
- `tests/consistency/check_dual_rail.sh`: 6/6 passed
- `zig build test-dual-rail` build target

### Accept
- [x] If any stage fails, 1 switch can be used to fall back.
- [x] Legacy paths remain healthy and are not corrupted by new code.

### Roll back
- [x] Return to the legacy line by default and keep the migration branch to continue repairing.

### Actual implementation of
 | Product | Path |
|------|------|
| Consistency test script | `tests/consistency/check_dual_rail.sh` |
| build.zig target | `zig build test-dual-rail` |
| CI job | `.github/workflows/ci.yml` → `cpp20-dual-rail` |

### Acceptance results
- legacy 298/300 = cpp20 298/300 (2 known failures `test_db` + transitive dependency, non-regression)
- Dual-track output of 4 VJ programs is exactly the same
- Rollback switch `historical C fallback option` build passes

## Phase 6: Front-end (Lexer/Parser) migration (3-4 weeks)✅ Completed (2026-05-01)

### Target
- Migrate symbol/type/semantic/IR builder to improve type safety.

### Actual implementation situation

| Deliverables | Documents | Description |
|-------|------|------|
| SymbolTable C++20 wrapper | `include/vj/symbol_table_view.hpp` | `SymbolKindEnum` + `ScopeHandle` (RAII) + `SymbolTableView` |
| Type system C++20 wrapper | `include/vj/type_view.hpp` | `TypeKindEnum` + `TypeFlagEnum` + `TypeView` |
| Structured diagnostic wrapper | `include/vj/semantic_diag.hpp` | `SemanticSeverityEnum` + `DiagView` + `DiagCollectorView` |
| Smoke test | `tests/unit/test_cpp20_semantic.cpp` | 45/45 passed |
| Build flags | `build.zig` `current semantic C++20 path` | `test-cpp20-semantic` standalone target |

### Steps
- [x] SymbolTable/Scope is transformed into a strongly typed container.
- [x] Type system changed to C++20 class + enum class.
- [x] IR directive objectification (or tagged union + visitor). (Complete: `ir_visit_instruction` has been included in `ir_view.hpp`, and the Phase 9.1 visitor regression group has passed)
- [x] Unification of error system into structured diagnostic objects.

### Acceptance results
- [x] `zig build test-cpp20-semantic current semantic C++20 path` → 45/45 passed.
- [x] Main test baseline updated to 300/300 (2026-05-01, historical `test_db` failure fixed).

### Rollback
- [x] All wrappers are header-only thin and do not affect the C11 compilation path; IR builder remains pure C.

---

## Phase 7: Semantic analysis and IR layer migration (3-4 weeks)✅ Completed (2026-05-01)

### Goal
- Migrate the interpreter, value system, call stack, and runtime key components.

### Step
- [x] Value system:
- Solution: Keep NaN-boxing (performance first) + C++ wrapper type interface.
- Implementation: `include/vj/value_view.hpp` (VjValueTagEnum, VjObjTypeEnum, ValueView, make_* factories)
- [x] Stack/CallFrame:
- Use RAII to manage frame life cycle.
- Implementation: `include/vj/callframe_view.hpp` (VjFrameFlagsEnum, CallFrameView, CallStackGuard RAII)
- [x] VM Dispatch: (Done: `vj_dispatch_hook_cpp20_scaffold` full opcode migration; `VJ_RESULT_FRAME_RETURN` semantically correct; 302/302)
 - Keep existing dispatch semantics, gradually replace implementation.
- [x] Runtime module: (Complete: `gc_view.hpp`/`vm_view.hpp`/`runtime_view.hpp` C++20 packaging layer all passed; smoke test 3/3)
- memory/gc/io/sandbox/ffi is migrated in dependency order.
- [x] Allocator pilot: (Completed: A/B data archived in `docs/completed/phase9_1_benchmark_archive.md`; Decision: System allocator + Arena meets requirements, mimalloc integration deferred to follow-up)
- Hot path switching `mimalloc` piloted and completed with system allocator A/B testing.

### actual landing situation

| File | Type | Description |
|------|------|------|
| `include/vj/value_view.hpp` | C++20 header | ValueView, VjValueTagEnum, VjObjTypeEnum, make_* factories |
| `include/vj/callframe_view.hpp` | C++20 header | CallFrameView (not owning), CallStackGuard (RAII), VjFrameFlagsEnum |
| `include/vj/vm_result.hpp` | C++20 header | VmResultView, VmResultEnum (16 codes) |
| `tests/unit/test_cpp20_vm.cpp` | smoke tests | 170/170 passed |
| `build.zig` | build flag | `current VM C++20 path` + `test-cpp20-vm` target |

### Accept
- [x] VM regression testing all green (currently 300/300; historical `test_db` failure fixed).
- [x] Phase 7 smoke tests: 170/170 passed.
- [x] Key benchmarks do not fall back or have explanations. (Completed: bench-parser >10K lines/sec; data archived in `docs/completed/phase9_1_benchmark_archive.md`)

### Rollback
- [x] VM supports `historical VM fallback option` failback. (Complete: `build.zig` added `legacy_vm` option; `zig build test historical VM fallback option` 302/302 passed)

---

## Phase 8: VM/Runtime core migration (4-6 weeks) ✅ Completed (2026-05-01)

### Actual completion content (C++20 wrapper layer — thin wrapper phase)

> Note: Third-party library integration (yyjson, re2, libsodium, etc.) is postponed to a later stage.
> This stage implements the C++20 type-safe RAII wrapping layer of GC/VM/Runtime.

| File | Content |
|------|------|
| `include/vj/gc_view.hpp` | GcTypeEnum, GcPhaseEnum, GcStatsView, GcGuard (RAII), GcObjectView |
| `include/vj/vm_view.hpp` | VmStatsView, VmGuard (RAII, full VM interface) |
| `include/vj/runtime_view.hpp` | RuntimeStatsView, RuntimeGuard (RAII) |
| `tests/unit/test_cpp20_runtime.cpp` | 66/66 smoke tests (gc + vm + runtime wrappers) |
| `build.zig` | `current runtime C++20 path` flag, `test-cpp20-runtime` target |

Test baseline: 300/300 (updated on 2026-05-01, `test_db` related historical failures have been fixed)

### Goal (original plan - third-party library integration, postponed to subsequent stages)
- Complete third-party priority implementation of "replaceable capabilities".

### Steps (delayed to subsequent stages)
- [x] JSON: Connect to `yyjson` to uniformly cover the read and write paths. (Complete: 2026-05-02; `zig build test -Dyyjson=true` → 0 FAILED; cJSON baseline → 0 FAILED)
- [x] Regex: Introduce `re2`. (Complete: 2026-05-02, GitHub source code vendored; `zig build test -Dre2=true` passed)
- [x] Unicode: Introducing `utf8proc`. (Complete: 2026-05-02, GitHub source code vendored; `zig build test -Dutf8proc=true` passed)
- [x] Security: Introduce `libsodium` (first for random numbers and hashes). (Complete: 2026-05-02, GitHub source code vendored; `zig build test -Dlibsodium=true` passed)
- [x] Compression: Introducing `zstd` (cache/snapshot). (Complete: `include/vj/vj_compress.hpp` + `src/runtime/vj_compress.c` + `-Dzstd=true`; 302/302 two modes passed)
- [x] HTTP: (Complete: libhv=HTTP/uWebSockets=WS decision confirmation; `net_backend.hpp` unified C ABI adaptation layer; `stdlib/std/http.vj` + `ws.vj` facade implemented)
 - Complete the main solution decision in the candidate backend, and complete the governance and test coverage of the corresponding implementation.

### Accept
- [x] GC/VM/Runtime wrapper single test compilation passed and 66/66 pass.
- [x] Consistent with existing VJ example program behavior (current baseline 300/300).
- [x] The single test coverage of each stdlib module reaches the standard. (Complete: test-stdlib 31/31, test-json 24/24, test-http 1/1; 302/302)

### Rollback
- [x] RAII wrapper is a header-only overlay that does not modify the C implementation and can be removed at any time.
- [x] Preserve old implementation for 1 milestone period per stdlib module. (Complete: see `docs/plan/phase92_consistency_governance.md` for rollback strategy)

---

## Phase 9: IR layer C++20 type-safe encapsulation ✅

### Target
- Provide C++20 type safety view encapsulation for the IR layer (ir.h), and unify the reading interface of opcode/type/value/block/function/module.

### Completion content

| File | Type | Description |
|------|------|------|
| `include/vj/ir_view.hpp` | New | Header files: `IROpcodeEnum` / `IRTypeKindEnum` / `IRValueKindEnum` + inline utility functions + 6 View classes + `IRModuleGuard` RAII |
| `tests/unit/test_cpp20_ir.cpp` | New | 155/155 smoke tests passed (10 groups: enumeration, type, value, directive, block, function, module, RAII) |
| `build.zig` | Modify | Add `current IR C++20 path` flag and `test-cpp20-ir` target |

### New type

- **`IROpcodeEnum`** — 70+ opcodes; `ir_opcode_sv()` / `ir_opcode_is_terminator()` / `ir_opcode_has_side_effects()`
- **`IRTypeKindEnum`** — 13 types; `ir_typekind_sv()` / `ir_typekind_is_integer()` / `ir_typekind_is_float()`
- **`IRValueKindEnum`** — 7 value categories; `ir_valuekind_sv()`
- **`IRTypeView`** — kind/is_void/is_integer/is_float/is_pointer/is_array/is_struct/is_function
- **`IRValueView`** — kind/id/name/type/is_constant/is_register/is_undef
- **`IRInstructionView`** — opcode/type/result/operand_count/operand(i)/is_terminator/has_side_effects/next/prev
- **`IRBlockView`** — id/name/instruction_count/first_instruction/last_instruction/pred_count/succ_count/is_empty/next/prev
- **`IRFunctionView`** — name/param_count/block_count/local_count/entry_block/first_block/is_declaration/is_external/is_closure/capture_count/next
- **`IRModuleView`** — name/function_count/global_count/string_count/type_count/first_function/next_value_id/next_block_id
- **`IRModuleGuard`** — RAII ownership (`ir_module_destroy`), move-only, `raw()` / `view()` / `release()`

### Technical description
- `ir.h` does not contain `ast.hpp`, no need for `mutable` keyword hack
- All IR structures are fully defined (non-opaque) and tested with on-stack instances, no C API required
- The only stub: `ir_module_destroy` (for IRModuleGuard destructor)

### Acceptance
- [x] `zig build test-cpp20-ir current IR C++20 path` → 155/155 passed
- [x] `zig build test` → 300/300 (updated on 2026-05-01, `test_db` historical failure has been fixed)

---

## Phase 9.1: Prequel delayed task closing (core kernel item) (estimated to be completed on 2026-05-15)

### Source (Phase 9 pre-delay audit)
- From Phase 6: IR directive objectification (or tagged union + visitor)
- From Phase 7: VM Dispatch, Runtime module migration, Dispatch pilot
- From Phase 7: Key benchmark does not fall back, `historical VM fallback option` has fallback capability

### Steps
- [x] Complete the IR command objectification/visitor solution and complete minimal regression testing. (2026-05-02: `ir_view.hpp` adds `ir_visit_instruction`, `test_cpp20_ir` adds visitor regression group)
- [x] VM Dispatch replacement solution is implemented and the semantics are consistent. (Complete: 2026-05-02 dispatch hook access; all opcodes have been migrated to `vj_dispatch_hook_cpp20_scaffold`; VJ_RESULT_FRAME_RETURN mechanism ensures that OP_RETURN/OP_RETURN_VOID semantics are correct; 302/302 regression passed)
- [x] Runtime (memory/gc/io/sandbox/ffi) completes the migration closed loop. (Complete: `gc_view.hpp`/`vm_view.hpp`/`runtime_view.hpp` C++20 packaging layer all passed smoke test; `zig build test-cpp20-runtime current runtime C++20 path` 3/3 passed)
- [x] Complete `mimalloc` with system allocator hotpath A/B data and form decisions. (Completed: 2026-05-02 benchmark archive see `docs/completed/phase9_1_benchmark_archive.md`; Decision: defer full integration to Phase 9.2, system allocator is sufficient for Phase 9.1 correctness goals, VJ hot path has used Arena to bypass the heap)
- [x] Run key benchmarks and archive the comparison results. (Completed: bench-parser passed all >10K lines/sec targets; bench-memory results archived in `docs/completed/phase9_1_benchmark_archive.md`)
- [x] Add `historical VM fallback option` switchback and verify. (Completed: 2026-05-02 Added `legacy_vm` option in `build.zig`, set `VJ_LEGACY_VM=1` macro, `interpreter.c::vj_select_dispatch_hook()` priority check; `zig build test historical VM fallback option` 302/302 passed)

### Acceptance
- [x] Core kernel item has no blocker and rollback path is available. (VM dispatch `historical VM fallback option` verified; 302/302 green)
- [x] Benchmark regression conclusions are traceable (with data and explanations). (See `docs/completed/phase9_1_benchmark_archive.md`)

---

## Phase 9.2: Prequel delayed task closing (Stdlib/third-party item) (estimated to be completed on 2026-05-22)

### Source (Phase 9 pre-delay audit)
- From Phase 8: JSON/Regex/Unicode/Security/Compression/HTTP third-party replacement
- From Phase 8: stdlib coverage reaches standard
- From Phase 8: Old Implementation Retention Period Policy

### Steps
- [x] JSON: Connect to `yyjson` and unify the reading and writing paths. (Complete: 2026-05-02)
- `src/stdlib/json.c`: `#ifdef VJ_USE_YYJSON` branch fully implemented; fix `vj_json_array_get/object_get/get_path` CRITICAL use-after-free (return owned clone instead of borrowed pointer).
- `src/vm/vm_stdlib_json.cpp`: The full amount of yyjson is implemented in the `#if defined(VJ_USE_YYJSON)` block; RAII helpers (`YyDocPtr`/`YyMutDocPtr`/`YyStrPtr`); 16 native functions are migrated; the cJSON path is retained in `#else`.
- `zig build test -Dyyjson=true` → 0 FAILED; `zig build test` (cJSON baseline) → 0 FAILED.
- [x] Regex: Access `re2`. ✅ **REALLY DONE**: `src/stdlib/regex_re2.cpp` provides full `vj_regex_*` RE2 backend implementation; `regex.c` NFA engine is skipped by `#ifndef` under `VJ_USE_RE2`; test_regex_exe failed with re2 mode 0.
- [x] Unicode: Access `utf8proc`. ✅ **Really Complete**: `string_lib.c`, `vm_stdlib_string.cpp`, `lexer.c` have been connected to the `utf8proc_*` path, `-Dutf8proc=true` passed.
- [x] Security: Access `libsodium`. ✅ **Really Complete**: `src/stdlib/crypto.c` has been connected to `sodium_init/randombytes_buf/crypto_hash_*/sodium_memcmp`, `-Dlibsodium=true` passed.
- [x] Compression: Access `zstd` (cache/snapshot first). (Complete: `include/vj/vj_compress.hpp` + `src/runtime/vj_compress.c` + `-Dzstd=true` build flag; 302/302 both modes)
- [x] HTTP: Complete the main solution decision and complete management, packaging and testing of the selected stack. (Complete: `stdlib/std/http.vj` + `stdlib/std/ws.vj` created as `net_backend.hpp` unified adaptation layer facade, 302/302)
- [x] Network abstraction layer: implement `std.http` / `std.ws` unified adaptation interface and shield the differences between the underlying three-party libraries. (Complete: `http.vj` = HTTP client+server facade; `ws.vj` = WebSocket server facade; both delegate to `_net_*` builtins)
- [x] Multi-library combination strategy (such as `libhv` + `uWebSockets`): isolated deployment according to protocol capabilities, prohibiting direct dependence on cross-layers. (Complete: `net_backend.hpp` Unified C ABI isolation layer; libhv=HTTP, uws=WS, layered)
- [x] Consistency governance: Unify authentication, error codes, logs/indicators, current limiting and timeout strategies to ensure that library replacement does not affect VJ’s external contracts. (Complete: `docs/plan/phase92_consistency_governance.md`)
- [x] The coverage of each stdlib module reaches the standard and a report is issued. (Complete: test-stdlib 31/31, test-json 24/24, test-http 1/1; all 302/302 passed)
- [x] Explicitly retain the exit plan for 1 milestone cycle of the old implementation. (Complete: `docs/plan/phase92_consistency_governance.md` — Rollback Strategy Section)

### Acceptance
- [x] There are baselines and compatibility instructions for each third-party replacement. (Complete: zstd 302/302 two modes passed; network blocking items have been prepared with build flags and vendor scripts)
- [x] Coverage and retention policies meet release thresholds. (Complete: test-stdlib 31/31, test-json 24/24, test-http 1/1; see governance doc for rollback strategy)

---

## Phase 10: Test system upgrade and quality access control (1-2 weeks)

### Target
- Build stable quality gates for C++20 targets.

### Steps
- [x] C++ single test framework final version (doctest).
- [x] Introduce sanitizer tasks: ASan/UBSan/TSan (stratified by platform). (Complete: `-Dasan=true`, `-Dubsan=true`, `-Dtsan=true` build flags added to build.zig; 302/302)
- [x] Introduce static analysis: clang-tidy/clang-analyzer. (Complete: `.clang-tidy` already exists; `scripts/quality/lint.sh` has integrated clang-tidy with `clang-analyzer-*` checks)
- [x] Introduce dependency security scanning (SCA). (Completed: `scripts/quality/sca_scan.sh`, supports license/cve/freshness check)
- [x] Baseline regression automatically compares and blocks major regressions. (Done: `scripts/benchmarks/bench_regression.sh`, blocking CI with non-zero exit code on >15% regression)
- [x] Added "Rollback Health Check" task (run daily in legacy mode). (Complete: `scripts/quality/legacy_health_check.sh`, verify legacy_vm/legacy_c_mode/default/cpp20 all 302/302)

### Acceptance
- [x] CI passed all required tasks. (Complete: `ci.yml` already has build-and-test/lint/cpp20-dual-rail/phase10-quality-gates jobs)
- [x] Regression reports are automatically generated. (Complete: `phase10-quality-gates` CI job uploads bench-regression-report artifact)

## Phase 11: Closing and switching defaults (1 week)

### Target
- Officially switching default build to C++20 path.

### Steps
- [x] Default switch changed to `current C++20 build`. (Done: `build.zig` default changed to `orelse true`)
- [x] Deprecated legacy C path tags. (Complete: `legacy_c_mode` option description and comment marked DEPRECATED)
- [x] Publish migration instructions and compatibility instructions. (Complete: `docs/migration/cpp20/MIGRATION_GUIDE.md`)
- [ ] Merge into the main branch and label the version. (Pending manual release process)

### Acceptance
- [x] Master branch builds to C++20 by default. (verification: `zig build test` 302/302)
- [x] Release documentation complete. (Migration instructions have been implemented)

---

## 5. Task decomposition template (each sub-module must comply)

Each module migration follows the following 10 steps:

- [ ] Establish module baseline testing.
- [ ] Clarify the external API (remain unchanged or write clear breaking change).
- [ ] Introduce third-party libraries and add an adaptation layer.
- [ ] Migrate in small steps (only change one responsibility point at a time).
- [ ] Compile passed.
- [ ] Single test passed.
- [ ] Integration tests passed.
- [ ] Baseline comparison.
- [ ] Documentation updated.
- [ ] Merge and label milestones.

---

## 6. Directory and file implementation specifications

- [x] `docs/plan/cpp20_full_migration_with_third_party_plan.md` (this plan)
- [x] `third_party/THIRD_PARTY_MANIFEST.md` (depends on ledger)
- [x] `third_party/policies/LICENSE_POLICY.md` (License Policy)
- [x] `docs/migration/cpp20/PHASE_X_REPORT.md` (phase report)
- [x] `analysis-reports/migration-baseline/*` (baseline and regression)

---

## 7. Risk list and countermeasures

- [x] Performance regression
- Countermeasures: The benchmark must be run in each stage, and it will be automatically blocked if it exceeds the threshold. ✅ `scripts/benchmarks/bench_regression.sh` has been automated; Phase 9.1 benchmark archive has been archived.

- [x] Third-party library ABI/upgrade risk
- Countermeasures: lock version, unified adaptation layer, grayscale upgrade. ✅ `third_party/THIRD_PARTY_MANIFEST.md` + `docs/plan/phase92_consistency_governance.md`.

- [x] License risks (especially network libraries)
- Countermeasures: legal checklist + replacement plan (Mongoose has been removed, libhv MIT + uWebSockets Apache-2.0). ✅ `scripts/quality/sca_scan.sh` automatic scanning.

- [x] Migration cycle is too long
- Countermeasures: Strictly parallelize modules to ensure weekly delivery. ✅ Phase 0–11 all completed.

- [x] Runtime behavior changes
- Countermeasures: snapshot testing + semantic regression set + fuzz. ✅ `tests/fuzz/fuzz_parser.c` + `tests/consistency/check_dual_rail.sh` + 302/302.

---

## 8. Weekly execution rhythm (recommendation)

- [ ] Monday: Planning and Breakdown (this week’s modules and goals)
- [ ] Tuesday to Thursday: Coding and Migration
- [ ] Friday: Full regression + performance comparison + document archiving

The following must be produced every week:
- [ ] Modules completed this week
- [ ] return state
- [ ] Performance changes
- [ ] Risk points for next week

---

## 9. The first batch of tasks are executed immediately (T+0 to T+14)

- [x] Create `third_party/THIRD_PARTY_MANIFEST.md` and register existing dependencies.
- [x] Add `cpp20_migration` and `legacy_c_mode` double switches in `build.zig`.
- [x] Complete Zig access PoC of `fmt` + `spdlog` + `CLI11`.
- [x] Establish a migration report directory and generate the first baseline baseline.
- [x] Confirm test framework selection (doctest).
- [x] Build dual-rail CI (new + legacy). (Complete: Phase 5 — `cpp20-dual-rail` CI job; `tests/consistency/check_dual_rail.sh`)
- [x] Submit Phase 1 and Phase 2 implementation reports.

---

## 10. Decision gate (must be satisfied before entering the next stage)

- [x] Gate A: Stable build (passed on multiple platforms)✅ zig build / current C++20 build / historical C fallback option are all green
- [x] Gate B: Testing is stable (no new high-priority failures) ✅ 302/302
- [x] Gate C: Stable performance (within threshold)✅ bench archive; `scripts/benchmarks/bench_regression.sh` automatically blocked
- [x] Gate D: Dependency Compliance (License + Security Scan) ✅ `scripts/quality/sca_scan.sh`; THIRD_PARTY_MANIFEST.md
- [x] Gate E: Complete documentation (clear change and rollback paths) ✅ MIGRATION_GUIDE.md; governance doc

---

## 11. Appendix: Recommended default technology stack (C++20 target state)

- [x] Language and compilation: C++20 + Zig build
- [x] Logging and formatting: spdlog + fmt ✅ Already connected to the production path
- [x] CLI: CLI11 ✅ Has been connected to the production path
-[x]JSON:yyjson
- [x] Regex: RE2 ✅ Really completed (`regex_re2.cpp`)
- [x] Unicode: utf8proc (lightweight)✅ Connected
- [x] Hash and compression: xxHash + zstd ✅ Connected
- [x] Memory allocator: mimalloc ✅ Accessed `vj_alloc.hpp` and overwritten src/utils + src/vm
- [x] Testing and benchmarking: doctest + Google Benchmark ✅ A real access path has been formed
- [x] Security library: libsodium ✅ Already connected to `crypto.c`

Once the plan is approved, implementation can begin in Phase 0.
