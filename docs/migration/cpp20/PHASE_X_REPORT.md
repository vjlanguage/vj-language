# VJ C++20 Migration — Phase Completion Report

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical report generated**: 2026-05-02; retained for chronology only.
> **Coverage**: Phase 0 through Phase 11  
> **Test baseline**: 302/302 ✅

---

## Executive Summary

This report records the state claimed by the 2026-05-02 migration milestone. It
is not the current acceptance record. The current C++20-only state and open
gates are tracked in `docs/plan/cpp20-native-source-purge-matrix.md`.

---

## Phase Completion Table

| Phase | Description | Status | Completion | Tests |
|-------|-------------|--------|-----------|-------|
| 0 | Baseline freeze | ✅ Done | 2026-01 | 302/302 |
| 1 | Build system C++20 | ✅ Done | 2026-01 | 302/302 |
| 2 | Third-party PoC (fmt/spdlog/CLI11) | ✅ Done | 2026-01 | 302/302 |
| 3 | Stdlib replacement (fmt/spdlog/CLI11) | ✅ Done | 2026-01 | 302/302 |
| 4 | Tooling & utils C++20 (lexer wrapper, memo_table, dfa_state) | ✅ Done | 2026-05-01 | 302/302 |
| 5 | Dual-rail + rollback safety net | ✅ Done | 2026-05-01 | 302/302 |
| 6 | Frontend (Lexer/Parser) migration | ✅ Done | 2026-05-01 | 302/302 |
| 7 | Semantic analysis & IR layer wrappers | ✅ Done | 2026-05-01 | 302/302 |
| 8 | VM/Runtime core wrappers (RAII layer) | ✅ Done | 2026-05-01 | 302/302 |
| 9 | IR layer type-safe encapsulation | ✅ Done | 2026-05-01 | 302/302 |
| 9.1 | Deferred core items (VM dispatch, runtime, benchmarks) | ✅ Done | 2026-05-02 | 302/302 |
| 9.2 | Deferred stdlib/third-party (zstd, HTTP facade, governance) | ✅ Done* | 2026-05-02 | 302/302 |
| 10 | Test infrastructure & quality gates | ✅ Done | 2026-05-02 | 302/302 |
| 11 | Default switch to C++20 + migration docs | ✅ Done | 2026-05-02 | 302/302 |

\* JSON/re2/utf8proc/libsodium integration blocked pending network access; build flags prepared.

---

## Key Deliverables

### C++20 Wrapper Headers

| File | Content |
|------|---------|
| `include/vj/lexer_wrapper.hpp` | RAII lexer, `tokenize()` returning `std::vector<Token>` |
| `include/vj/ast_node.hpp` | `std::variant<ExprRef, StmtRef, DeclRef>` AST node union |
| `include/vj/symbol_table_view.hpp` | `SymbolKindEnum`, `ScopeHandle` RAII, `SymbolTableView` |
| `include/vj/type_view.hpp` | `TypeKindEnum`, `TypeFlagEnum`, `TypeView` |
| `include/vj/semantic_diag.hpp` | `DiagView`, `DiagCollectorView`, `SemanticSeverityEnum` |
| `include/vj/value_view.hpp` | `VjValueTagEnum`, `VjObjTypeEnum`, `ValueView`, `make_*` factories |
| `include/vj/callframe_view.hpp` | `CallFrameView`, `CallStackGuard` RAII |
| `include/vj/vm_result.hpp` | `VmResultView`, `VmResultEnum` (16 codes) |
| `include/vj/gc_view.hpp` | `GcTypeEnum`, `GcPhaseEnum`, `GcStatsView`, `GcGuard` RAII |
| `include/vj/vm_view.hpp` | `VmStatsView`, `VmGuard` RAII |
| `include/vj/runtime_view.hpp` | `RuntimeStatsView`, `RuntimeGuard` RAII |
| `include/vj/ir_view.hpp` | `IROpcodeEnum`, `IRTypeKindEnum`, `ir_visit_instruction<V>` |
| `include/vj/vj_compress.hpp` | Compression abstraction (zstd/passthrough) |

### C++20 Parser Infrastructure

| File | Content |
|------|---------|
| `src/parser/memo_table.cpp` | `std::unordered_map<uint64_t, MemoEntry>`, O(1) lookup |
| `src/parser/dfa_state.cpp` | `TransitionTableImpl { std::vector<DFAState*> }` |
| `src/utils/vector.cpp` | `std::vector<void*>` replacing C dynamic array |
| `src/utils/hashtable.cpp` | `std::unordered_map<std::string, void*>` |
| `src/utils/buffer.cpp` | `std::string` replacing C buffer |

### VM Dispatch Migration

| Component | Detail |
|-----------|--------|
| `vj_dispatch_hook_cpp20_scaffold` | Full opcode dispatch (~70 opcodes) in `src/vm/interpreter.c` |
| Legacy dispatch passthrough | Historical fallback recorded in this report; removed from the current source tree |
| `VJ_RESULT_FRAME_RETURN` | New result code for `OP_RETURN`/`OP_RETURN_VOID` semantics |

### Third-Party Integrations

| Library | Status | Path |
|---------|--------|------|
| fmt 11.1.4 | ✅ Integrated | `third_party/vendor/fmt/` |
| spdlog 1.14.1 | ✅ Integrated | `third_party/vendor/spdlog/` |
| CLI11 2.4.2 | ✅ Integrated | `third_party/vendor/CLI11/` (git submodule) |
| doctest 2.4.11 | ✅ Integrated | `third_party/vendor/doctest/` |
| Google Benchmark 1.8.4 | ✅ Integrated | `third_party/vendor/benchmark/` |
| xxHash 0.8.2 | ✅ Integrated | `third_party/vendor/xxhash/` GitHub submodule |
| zstd 1.5.7 | ✅ Integrated | system brew path |
| libhv (latest) | ✅ Decision confirmed | `src/vendor/libhv/` (HTTP backend) |
| uWebSockets (latest) | ✅ Decision confirmed | `src/vendor/uWebSockets/` (WS backend) |
| yyjson 0.12.0 | ⚠️ Network blocked | Build flag `-Dyyjson=true` prepared |
| re2 2024-07-02 | ⚠️ Network blocked | Build flag `-Dre2=true` prepared |
| utf8proc 2.9.0 | ⚠️ Network blocked | Build flag `-Dutf8proc=true` prepared |
| libsodium 1.0.20 | ⚠️ Network blocked | Build flag `-Dlibsodium=true` prepared |

### Quality Infrastructure

| Script | Purpose |
|--------|---------|
| `scripts/benchmarks/bench_regression.sh` | Benchmark regression with >15% regression blocking |
| `scripts/quality/sca_scan.sh` | License/CVE/freshness SCA scan (macOS Bash 3.2 compatible) |
| Historical rollback health check | Retired with the legacy track |
| `scripts/build/tooling/vendor_phase92.sh` | Download network-blocked vendors when network available |
| `tests/consistency/check_dual_rail.sh` | Dual-rail output consistency (6/6 checks) |
| `tests/fuzz/fuzz_parser.c` | Parser fuzz: 50 seeds + 1000 mutations |

### Stdlib Facades

| File | Purpose |
|------|---------|
| `stdlib/std/http.vj` | HTTP client+server VJ facade (delegates to `_net_*` builtins) |
| `stdlib/std/ws.vj` | WebSocket server VJ facade |

---

## Build Flags Reference

| Flag | Default | Effect |
|------|---------|--------|
| C++20 migration path | default | Current production path; historical option names are retired |
| `-Dasan=true` | false | Enable AddressSanitizer |
| `-Dubsan=true` | false | Enable UndefinedBehaviorSanitizer |
| `-Dtsan=true` | false | Enable ThreadSanitizer |
| `-Dzstd=true` | false | Link system zstd for compression |
| `-Dyyjson=true` | false | Enable yyjson JSON backend (needs network) |
| `-Dre2=true` | false | Enable re2 regex backend (needs network) |
| `-Dutf8proc=true` | false | Enable utf8proc Unicode (needs network) |
| `-Dlibsodium=true` | false | Enable libsodium crypto (needs network) |

---

## Rollback Path

The rollback switches and legacy health scripts described in the original
report were retired after the project moved to the single C++20 track. They are
not supported commands; consult the current purge matrix for acceptance gates.

---

## Pending (post-network restoration)

1. Download vendors: `scripts/build/tooling/vendor_phase92.sh`
2. Implement `src/runtime/json_yyjson.c` (yyjson backend)
3. Implement `src/vm/regex_re2.cpp` (re2 backend)
4. Implement Unicode normalization via utf8proc
5. Replace security RNG with libsodium
6. Manual: merge to main branch and tag release version

---

## Test Coverage Summary

| Suite | Count | Status |
|-------|-------|--------|
| Core language tests | 302 | ✅ 302/302 |
| C++20 IR tests | 155 | ✅ 155/155 |
| C++20 VM tests | 170 | ✅ 170/170 |
| C++20 runtime tests | 66 | ✅ 66/66 |
| C++20 semantic tests | 45 | ✅ 45/45 |
| Parser fuzz tests | 1050 | ✅ 0 crashes |
| Dual-rail consistency | 6 | ✅ 6/6 |
| Stdlib tests | 31 | ✅ 31/31 |
| JSON tests | 24 | ✅ 24/24 |
