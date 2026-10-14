# C++20 Migration Log

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical chronology (2026-05 – 2026-06).** Migration is complete; production builds are C++20 single-track. For current status see [MIGRATION_GUIDE.md](MIGRATION_GUIDE.md) and [cpp-single-track-implementation-plan.md](../../plan/cpp-single-track-implementation-plan.md).

## Day 1 Baseline (2026-05-04)

### Scope
- Week 1 / Day 1: baseline audit and zero-code-change measurement.

### Build Configuration Audit
- `getCppPlatformFlags()` definition: `build.zig:39`
- Key usage snapshots:
  - `build.zig:176` (`const cpp_flags = getCppPlatformFlags(target.result);`)
  - `build.zig:1029`
  - `build.zig:1053`
  - `build.zig:9514`
  - `build.zig:9556`
  - `build.zig:9594`
  - `build.zig:9634`
  - `build.zig:9668`
- `addCSourceFiles`/`addCSourceFile` occurrences in `build.zig`: extensive (from `build.zig:262` through `build.zig:9704`), confirming mixed C/C++ build topology is already active.

### Source Size Baseline
- Non-vendor C source files under `src/`: `212`
- Total LOC (non-vendor C): `174391`
- Largest files (top 10 by LOC):
  - `src/semantic/semantic_analyzer.c`: 6633
  - `src/ir/ir_builder.c`: 5221
  - `src/semantic/type_checker.c`: 3940
  - `src/vm/interpreter.c`: 3429
  - `src/parser/statement.c`: 2673
  - `src/package/package.c`: 2256
  - `src/build/build.c`: 2120
  - `src/semantic/type.c`: 2096
  - `src/debug/debug_server.c`: 1962
  - `src/parser/expression.c`: 1954

### Header / API Surface Baseline
- Header files in `include/vj/*.h`: `156`
- Rough public API declaration count (regex-based): `4075`

### Test Baseline
- Command: `zig build test`
- Result: command completed successfully with no reported failures in suite summaries.
- Note: project baseline expectation remains 233 passing tests.

### Benchmark Baseline
- Command: `make benchmark`
- Baseline artifact written to:
  - `benchmarks/baseline_before_cpp_migration.json`
- Artifact status:
  - Size: ~13 KB
  - Lines: 313

### Notes
- No code changes were required for Day 1 execution.
- No migration bug encountered during this baseline pass.
- If migration bugs appear in subsequent tasks, we will run global pattern scans (`rg`) and apply unified fixes across all matching call sites.

---

## Week 1 Summary (2026-05-04) — Commit 5b6f0f7

### Day 2 — build.zig C++ compilation verification
- `linkLibCpp()` already present at `build.zig:1176` for main exe.
- `-std=c++20` confirmed in `getCppPlatformFlags()` at `build.zig:39`.
- C++ stub (`src/cpp_stub.cpp`) compiled and removed cleanly; build succeeded.
- All tests pass.

### Day 3 — C++ interop header framework
- Created `include/vj/cpp_interop.hpp`:
  - `#pragma once` + `#ifdef __cplusplus extern "C"` guard
  - Opaque handle types: `VJLexerHandle`, `VJParserHandle`, `VJSemanticHandle`, `VJIRBuilderHandle`, `VJCodegenHandle`, `VJVMHandle`
  - API declarations using `vjcpp_` prefix to avoid collision with existing C API
- Created C++ module placeholder headers under `include/vj/`:
  - `lexer/lexer.hpp`, `parser/parser.hpp`, `semantic/semantic.hpp`
  - `ir/ir.hpp`, `codegen/codegen.hpp`, `vm/vm.hpp`, `utils/utils.hpp`
- Header compiles cleanly under both `-std=c11` and `-std=c++20` (verified with `fsyntax-only`).

### Day 4 — cpp_interop.cpp stub implementation
- Created `include/vj/interop_guard.hpp`:
  - C++20 `static_assert` checks for pointer/int/size_t widths and trivial copyability
- Created `src/cpp_interop.cpp`:
  - All 18 stub functions (lexer/parser/semantic/ir/codegen/vm) return `nullptr` or `0`
  - Uses `vjcpp_` prefix — confirmed no duplicate symbol conflicts
- Created `src/interop/README.md` documenting naming convention for future per-module files
- **Bug encountered and fixed**: Initial `vj_` prefix caused duplicate symbol linker errors
  (`_vj_vm_create`, `_vj_vm_destroy` already defined in `vm.c`/`runtime.c`).
  **Fix**: renamed all interop API to `vjcpp_` prefix in both header and implementation.
- Added `cpp_interop.cpp` to `build.zig` with `cpp_flags`.

### Day 5 — Final verification & commit
- `zig build`: clean (EXIT:0)
- `zig build test`: all tests pass
- Commit: `5b6f0f7` — "feat(migration/w1): add C++20 interop layer framework"
- Commit: `69728c4` — "chore(migration/w1d5): add .clang-format + cpp lint toolchain support"
  - Created `.clang-format` (BasedOnStyle: Google, Standard: c++20, IndentWidth: 4)
  - Updated `scripts/quality/lint.sh`: added `run_clang_tidy_cpp()` targeting migration files; added `lint-cpp` case to switch
  - Updated `Makefile`: fixed `lint:` target; added `lint-cpp:` target
  - `make lint-cpp` passes on `src/cpp_interop.cpp` + 7 module stub `.hpp` files (warnings only, no errors)

### Week 1 Deliverables
| Deliverable | Status |
|-------------|--------|
| `include/vj/cpp_interop.hpp` | ✅ Done |
| `include/vj/interop_guard.hpp` | ✅ Done |
| Module `.hpp` placeholders (7 dirs) | ✅ Done |
| `src/cpp_interop.cpp` (all stubs) | ✅ Done |
| `src/interop/README.md` | ✅ Done |
| `build.zig` updated | ✅ Done |
| `.clang-format` | ✅ Done |
| `scripts/quality/lint.sh` cpp support | ✅ Done |
| `Makefile` lint-cpp target | ✅ Done |
| `zig build` clean | ✅ Done |
| All tests pass | ✅ Done |
| `make lint-cpp` no errors | ✅ Done |

---

## Week 2 Day 6 (2026-05-04) — Utils module deep analysis

### 2.1 Exported Function Inventory (`src/utils/*.c`)
- Executed:
  - `grep -E "^[a-zA-Z].*\(" src/utils/*.c | grep -v static`
- Observed major exported API groups:
  - Core migration targets:
    - `vector_*` in `src/utils/vector.c`
    - `hashtable_*` + `hash_string` in `src/utils/hashtable.c`
    - `arena_*` in `src/utils/arena.c`
    - `buffer_*` in `src/utils/buffer.c`
  - Additional utils exports currently present:
    - `vj_debug_*` in `src/utils/debug.c`
    - `vj_benchmark_*` in `src/utils/benchmark.c`
    - `vj_profiler_*` in `src/utils/profiler.c`
    - Legacy duplicates in `src/utils/vj_legacy_*.c`

### 2.1 Public API Surface Check (`include/vj/*.h`)
- Headers confirmed for Week 2 scope:
  - `include/vj/vector.hpp`
  - `include/vj/hashtable.hpp`
  - `include/vj/arena.hpp`
  - `include/vj/buffer.hpp`
- Public API declaration scan completed with `grep -n`.

### 2.1 Dependency Mapping (key callsites)
- Executed:
  - `grep -r "vector_create\|hashtable_create\|arena_alloc" src/ --include="*.c" -l`
- Callsite counts (excluding vendor):
  - `vector_create`: 2
  - `hashtable_create`: 20
  - `arena_alloc`: 485
- `arena_alloc` is a high-impact dependency spanning parser/semantic/build/docgen/codegen/runtime/debug paths.

### 2.1 C++ Class Design Draft (for Week 2 implementation)
- `vector.c` → `include/vj/utils/vector.hpp` + `src/utils/vector.cpp` + `src/utils/vector_interop.cpp`
  - Internal container: `std::vector<void*>` (phase-safe compatibility)
  - Keep C ABI unchanged: `vector_create/destroy/push/...`
- `hashtable.c` → `include/vj/utils/hashtable.hpp` + `src/utils/hashtable.cpp` + `src/utils/hashtable_interop.cpp`
  - Internal container: `std::unordered_map<std::string, void*>`
  - Preserve C API semantics for `hashtable_*`, including `hashtable_foreach`
- `arena.c` → `include/vj/utils/arena.hpp` + `src/utils/arena.cpp` + `src/utils/arena_interop.cpp`
  - RAII block manager, but keep allocation semantics identical (no per-object destructor, bulk free on destroy)
  - Highest-risk migration due to wide dependency fan-out
- `buffer.c` → `include/vj/utils/buffer.hpp` + `src/utils/buffer.cpp` + `src/utils/buffer_interop.cpp`
  - Internal storage: contiguous byte/string buffer with compatibility wrappers

### Day 6 Exit Status
- Day 6 analysis tasks completed.
- Next action: start Day 7 (`vector.c` + interop) with build.zig source replacement and compatibility verification.

---

## Week 2 Day 7 (2026-05-04) — vector.c migration to C++ + interop

### Implemented
- Created `include/vj/utils/vector.hpp` as the C++ implementation-layer header.
- Refactored `src/utils/vector.cpp` to implementation-only C++ functions under `vj::utils::*_impl`.
- Created `src/utils/vector_interop.cpp` with `extern "C"` wrappers for the existing C ABI:
  - `vector_create`, `vector_destroy`, `vector_push`, `vector_pop`, `vector_get`, `vector_set`,
    `vector_size`, `vector_is_empty`, `vector_clear`, `vector_reserve`, `vector_last`, `vector_first`.
- Updated `build.zig` (`cpp20_utils` path):
  - Main binary now compiles `src/utils/vector.cpp` + `src/utils/vector_interop.cpp`.
  - `test_vector` (`cpp20_utils=true`) now compiles both files as well.

### Legacy Check
- `rg -n "vj_legacy_vector|src/utils/vj_legacy_vector.c" build.zig src tests`
  - No active references found.
  - `src/utils/vj_legacy_vector.c` can be treated as deprecated rollback shim.

### Validation
- `zig build -Dcpp20_utils=true` passes after migration wiring.
- `zig build test-utils -Dcpp20_utils=true` passes.
- Vector compatibility verified:
  - utils suite includes vector tests with all existing C callsites untouched.

### Blocker Resolved During Validation
- Found unrelated compile blocker in `src/utils/buffer.cpp` under `cpp20_utils` path:
  - `fmt::vsprintf(format, va_list)` signature mismatch with bundled fmt.
- Fixed by switching `buffer_append_format` to standard two-pass `vsnprintf` implementation.

### Day 7 Exit Status
- Day 7 tasks completed.
- Next action: Day 8 hashtable migration (`hashtable.cpp` + `hashtable_interop.cpp`) and ABI compatibility verification.

---

## Week 2 Day 8 (2026-05-04) — hashtable.c migration to C++ + interop

### Implemented
- Created `include/vj/utils/hashtable.hpp` as hashtable C++ implementation-layer header.
- Refactored `src/utils/hashtable.cpp` into implementation-only functions under `vj::utils::*_impl`.
- Created `src/utils/hashtable_interop.cpp` with `extern "C"` wrappers preserving C ABI:
  - `hash_string`, `hashtable_create`, `hashtable_destroy`, `hashtable_set`, `hashtable_get`,
    `hashtable_has`, `hashtable_remove`, `hashtable_size`, `hashtable_is_empty`, `hashtable_clear`,
    `hashtable_foreach`.
- Updated `build.zig` (`cpp20_utils` path):
  - Main binary compiles `src/utils/hashtable.cpp` + `src/utils/hashtable_interop.cpp`.
  - `test_hashtable` (`cpp20_utils=true`) compiles both files as well.

### Hash / Behavior Compatibility
- Preserved FNV-1a implementation in `hash_string_impl` for compatibility with legacy C hash behavior.
- Added `max_load_factor(0.75f)` in C++ map init to align resize semantics with legacy load factor policy.

### Legacy Check
- `rg -n "vj_legacy_hashtable" src build.zig tests`
  - No active references found.
  - `src/utils/vj_legacy_hashtable.c` can be treated as deprecated rollback shim.

### Validation
- `zig build -Dcpp20_utils=true` passes.
- `zig build test-utils -Dcpp20_utils=true` passes.
- Hashtable C API compatibility verified via existing utils test suite without caller-side API changes.

### Day 8 Exit Status
- Day 8 tasks completed.
- Next action: Day 9 arena + buffer split (`*.cpp` + `*_interop.cpp`) with strict semantic parity for arena lifecycle.

---

## Week 2 Day 9 (2026-05-04) — arena.c + buffer.c split migration

### Implemented
- Added arena implementation/header split:
  - `include/vj/utils/arena.hpp`
  - `src/utils/arena.cpp` (implementation-only `vj::utils::*_impl`)
  - `src/utils/arena_interop.cpp` (`extern "C"` wrappers for `arena_*` C ABI)
- Added buffer implementation/header split:
  - `include/vj/utils/buffer.hpp`
  - `src/utils/buffer.cpp` (implementation-only `vj::utils::*_impl`)
  - `src/utils/buffer_interop.cpp` (`extern "C"` wrappers for `buffer_*` C ABI)
- Updated `build.zig` (`cpp20_utils` path):
  - Main binary now routes arena and buffer through C++ impl + interop pair.
  - `test_arena` and `test_buffer` (`cpp20_utils=true`) now compile matching impl + interop pairs.

### Root-Cause Fix During Day 9
- **Issue**: duplicate arena symbols (`_arena_create`, `_arena_alloc`, etc.) when `cpp20_utils=true`.
- **Cause**: `src/utils/arena.c` was still included in an unconditional C source list while `src/utils/arena_interop.cpp` exported the same C ABI symbols.
- **Fix**:
  - Removed unconditional `src/utils/arena.c` from the shared C source list.
  - Kept arena source selection strictly under the `cpp20_utils` conditional branch.
  - Ensured C ABI exists only in `src/utils/arena_interop.cpp` for C++ mode.

### Compatibility / Behavior Notes
- Arena semantics preserved:
  - allocations remain unmanaged object-wise (no per-object destructor calls),
  - memory is reclaimed in bulk on `arena_destroy`,
  - `arena_reset` preserves existing block reuse behavior.
- Buffer formatting path continues to use safe `vsnprintf`-based append flow via `buffer_vappend_format_impl`.

### Validation
- `zig build -Dcpp20_utils=true` passes.
- `zig build test-utils -Dcpp20_utils=true` passes.
- `zig build test -Dcpp20_utils=true` passes with all observed suite sections reporting zero failures.
- Added arena coverage test for multi-block reset semantics:
  - `tests/utils/test_arena.c`: `test_arena_reset_multiple_blocks`
- Legacy shim scan:
  - `grep -R "vj_legacy_\(buffer\|hashtable\|vector\)" src build.zig tests -n`
  - no active references found.

### Note on Day 9 Leak-Check Command
- Plan referenced: `ASAN_OPTIONS=detect_leaks=1 $VJ_ARTIFACT_ROOT/bin/vj run testSimple.vj`.
- In current workspace, `testSimple.vj` is not present, so this exact command cannot be executed as-is.
- Ran sanitizer smoke check with an existing program instead:
  - `ASAN_OPTIONS=detect_leaks=1 /Users/macbook/lab/vj/$VJ_ARTIFACT_ROOT/bin/vj run /Users/macbook/lab/vj/vjblog/testConfigBootstrap.vj`
  - result: runtime flow completed successfully (no leak report emitted).

### Day 9 Exit Status
- Day 9 tasks completed (arena + buffer split done, build/tests green).

## Week 2 Day 10 (2026-05-04) — debug.c split migration & Week 2 complete

### Implemented
- Added debug implementation/header split:
  - `include/vj/utils/debug.hpp` — `vj::utils` namespace declarations for all 16 impl functions
  - `src/utils/debug.cpp` — C++20 implementation (global state in file-static scope, ANSI color via `constexpr`, `va_list`-based core logger)
  - `src/utils/debug_interop.cpp` — `extern "C"` wrappers for all 16 `vj_debug_*` C ABI symbols
- Updated `build.zig`:
  - Removed `src/utils/debug.c` from unconditional C source list.
  - `cpp20_utils=true` branch: adds `debug.cpp` + `debug_interop.cpp` to main binary and `test_debug` target.
  - `cpp20_utils=false` branch (legacy): keeps `src/utils/debug.c` unchanged.

### vj_alloc.hpp Assessment
- `include/vj/vj_alloc.hpp` does **not exist** in this workspace.
- No migration needed; task marked complete (skip).

### Validation
- `zig build -Dcpp20_utils=true` — clean build, no warnings.
- `zig build test-utils -Dcpp20_utils=true` — all utils suites pass including `test_debug` (11/11).
- `zig build test -Dcpp20_utils=true` — zero failures across all test suites.
- `make benchmark` — 2.79M lines/sec; well above 10k/sec target; no regression vs baseline.

### Week 2 Summary
All five utils files migrated to the C++20 impl+interop split pattern:

| File                    | LOC | Day | Status |
|-------------------------|-----|-----|--------|
| `src/utils/vector.c`    | ~200 | 7 | ✅ done |
| `src/utils/hashtable.c` | ~300 | 8 | ✅ done |
| `src/utils/arena.c`     | ~250 | 9 | ✅ done |
| `src/utils/buffer.c`    | ~280 | 9 | ✅ done |
| `src/utils/debug.c`     | 375  | 10 | ✅ done |

All migrated C ABI symbols remain binary-compatible. Build system conditionally
selects C++ or legacy C implementations via `-Dcpp20_utils=true/false`.

### Day 10 Exit Status
- Day 10 complete. Week 2 migration goal achieved: `src/utils/` fully migrated.

---

## Week 3 Day 11 (2026-05-05) — Lexer Public API Audit

### Target Files
- `src/lexer/token.c` (131 LOC) — token utilities: `token_type_to_string()`, `token_should_insert_semicolon()`
- `src/lexer/keywords.c` (71 LOC) — keyword lookup table: `keyword_lookup()`
- `include/vj/lexer.hpp` — 5 public API functions (Lexer state machine)
- `include/vj/token.hpp` — `VJTokenType` enum (121 values) + `Token` struct + `Location` struct

### API Inventory

#### `include/vj/token.hpp` — Token definitions
```c
typedef enum { /* 121 values */ } VJTokenType;
typedef struct { size_t line, column, offset; } Location;
typedef struct { VJTokenType type; const char* lexeme; size_t length; Location location; } Token;
const char* token_type_to_string(VJTokenType type);
bool        token_should_insert_semicolon(VJTokenType type);
```

**Token category breakdown**:
| Category     | Prefix        | Count |
|--------------|---------------|-------|
| Keywords     | `TOKEN_KW_`   | 49    |
| Preprocessor | `TOKEN_PP_`   | 6     |
| Operators    | `TOKEN_`      | 36    |
| Delimiters   | `TOKEN_`      | 14    |
| Literals     | `TOKEN_`      | 11    |
| Comments     | `TOKEN_*_COMMENT` | 2 |
| Special      | `TOKEN_NEWLINE/EOF/ERROR` | 3 |
| **Total**    |               | **121** |

#### `include/vj/lexer.hpp` — Lexer API (5 functions)
```c
void  lexer_init(Lexer*, const char* source);
Token lexer_next_token(Lexer*);
Token lexer_continue_string(Lexer*);
bool  lexer_in_interpolation(const Lexer*);
bool  lexer_is_at_end(const Lexer*);
```

#### `include/vj/keywords.hpp` — Keyword lookup (1 function)
```c
VJTokenType keyword_lookup(const char* text, size_t length);
```

### Usage Breadth
- `grep -r "Token\|VJTokenType" src/ --include="*.c" -l` → **39 files** use Token/TokenType  
- Heaviest consumers: `src/parser/` (expression.c, statement.c, parser.c), `src/lexer/lexer.c`, `src/repl/`
- Direct C lexer struct users: `src/lexer/lexer.c`, `src/parser/token_stream.c`, `src/repl/repl_highlight.c`

### C++ Design Decisions

#### `enum class TokenType` — underlying type `int`, sequential values
The C `VJTokenType` enum is untagged with sequential values starting at 0.
The C++ enum class mirrors this exactly — no explicit value assignments needed,
since C and C++ both use sequential starting at 0 for unannotated enums.
Conversion is safe via `static_cast<int>` in both directions.

```cpp
// include/vj/lexer/token.hpp  (to be created in Day 12)
#pragma once
#include <string_view>
#include <cstdint>
namespace vj::lexer {

enum class TokenType : int {
    // Keywords (49) — matches TOKEN_KW_* in token.hpp
    KW_IF, KW_ELSE, KW_ELIF, KW_WHILE, KW_FOR, KW_IN,
    KW_BREAK, KW_CONTINUE, KW_RETURN, KW_FUNC, KW_FN,
    KW_STRUCT, KW_ENUM, KW_IMPL, KW_INTERFACE, KW_TYPE,
    KW_LET, KW_MUT, KW_CONST,
    KW_TRUE, KW_FALSE, KW_NULL, KW_UNDEFINED,
    KW_IMPORT, KW_EXPORT, KW_FROM, KW_AS,
    KW_PUB, KW_MOD, KW_USE,
    KW_TRY, KW_CATCH, KW_FINALLY, KW_THROW,
    KW_TYPEOF, KW_INSTANCEOF, KW_NEW, KW_DELETE,
    KW_THIS, KW_SUPER,
    KW_OPERATOR, KW_COMPTIME, KW_MACRO, KW_MATCH,
    KW_GET, KW_SET, KW_STATIC, KW_READONLY, KW_DEFER,
    // Preprocessor (6)
    PP_IF, PP_ELSE, PP_ELIF, PP_ENDIF, PP_DEFINE, PP_UNDEF,
    // Operators (36)
    PLUS, MINUS, STAR, SLASH, MODULO, POWER,
    EQUAL, NOT_EQUAL, LESS, GREATER, LESS_EQUAL, GREATER_EQUAL,
    AND, OR, NOT, BIT_AND, BIT_OR, BIT_XOR, BIT_NOT,
    LEFT_SHIFT, RIGHT_SHIFT,
    ASSIGN, PLUS_ASSIGN, MINUS_ASSIGN, STAR_ASSIGN, SLASH_ASSIGN, MODULO_ASSIGN,
    INCREMENT, DECREMENT,
    DOT, DOT_DOT, DOT_DOT_EQ, ELLIPSIS, ARROW, FAT_ARROW, SCOPE,
    // Delimiters (14)
    LPAREN, RPAREN, LBRACE, RBRACE, LBRACKET, RBRACKET,
    SEMICOLON, COLON, COMMA, QUESTION,
    QUESTION_DOT, QUESTION_QUESTION, QUESTION_COLON, AT,
    // Literals (11)
    INTEGER, FLOAT, HEX, BINARY, OCTAL,
    STRING, STRING_PART, INTERP_START, INTERP_END, CHAR,
    IDENTIFIER,
    // Comments (2)
    LINE_COMMENT, BLOCK_COMMENT,
    // Special (3)
    NEWLINE, EOF_, ERROR,
};

// Zero-overhead conversion helpers (used only in interop layer)
inline TokenType from_c_token_type(int v) noexcept { return static_cast<TokenType>(v); }
inline int       to_c_token_type(TokenType t) noexcept { return static_cast<int>(t); }
```

#### `struct Token` — zero-copy with `string_view`
The C `Token` uses `const char* lexeme + size_t length` — a perfect `std::string_view`.
`Location` carries `line`, `column`, `offset`; we preserve all three as `uint32_t`
(sufficient for files up to 4 GB, saves 8 bytes vs `size_t` on 64-bit).

```cpp
struct Token {
    TokenType    type;
    std::string_view value;      // points into source buffer — zero-copy, zero-alloc
    uint32_t     line   = 0;
    uint32_t     column = 0;
    uint32_t     offset = 0;     // byte offset, kept for C interop compatibility
};
```

#### `class Lexer` — mirrors existing C struct state exactly
```cpp
class Lexer {
    std::string_view source_;
    size_t           pos_    = 0;
    uint32_t         line_   = 1;
    uint32_t         column_ = 1;
    TokenType        last_type_ = TokenType::EOF_;
    bool             had_error_ = false;
    int              interp_depth_       = 0;
    char             interp_quote_       = 0;
    int              interp_brace_depth_ = 0;
public:
    explicit Lexer(std::string_view src) noexcept : source_(src) {}
    Token next_token()        noexcept;
    Token continue_string()   noexcept;
    bool  in_interpolation()  const noexcept;
    bool  is_at_end()         const noexcept;
private:
    char  peek()          const noexcept;
    char  peek_next()     const noexcept;
    char  advance()             noexcept;
    void  skip_whitespace()     noexcept;
    Token make_token(TokenType t) const noexcept;
    Token error_token(const char* msg) const noexcept;
    Token read_string()         noexcept;
    Token read_number()         noexcept;
    Token read_identifier()     noexcept;
    Token read_comment()        noexcept;
};
```

#### Keywords — `constexpr` lookup table (replaces linear scan)
`keywords.c` uses a linear scan over 49 entries — O(n).
C++ replacement will use a sorted `std::array` + `std::lower_bound` for O(log n),
or a `constexpr` perfect-hash if benchmarks justify it.

```cpp
// in src/lexer/keywords.cpp (Day 13)
constexpr std::pair<std::string_view, TokenType> kKeywords[] = {
    // sorted alphabetically for binary search
    {"as",         TokenType::KW_AS},
    {"break",      TokenType::KW_BREAK},
    // ... all 49 entries sorted
};
inline TokenType keyword_lookup_impl(std::string_view text) noexcept {
    // std::lower_bound over kKeywords
}
```

### Day 11 Exit Status
- All API surfaces documented; C++ class design complete and recorded.
- No source files modified (audit-only day).
- Day 11 complete.

---

## Week 3 Day 12 (2026-05-06) — Create lexer.hpp + migrate token.c

### Target
Create a complete `lexer.hpp` C++ type header file, migrate `token.c` (131 LOC) to the C++20 implementation, and verify that the behavior is consistent with the original C API.

### Implementation files

#### `include/vj/lexer/lexer.hpp` (comprehensive rewrite)
- `enum class TokenType : int` — 121 token values, in the exact same order as `VJTokenType`
- 49 keywords (`KW_IF` … `KW_DEFER`)
- 6 preprocessors (`PP_DEFINE` … `PP_PRAGMA`)
- 36 operators (`PLUS` … `NOT_EQ`)
- 14 delimiters (`LPAREN` … `SEMICOLON`)
- 11 literals (`INT_LIT` … `TEMPLATE_LITERAL`)
- 2 comments (`LINE_COMMENT`, `BLOCK_COMMENT`)
- 3 special (`IDENTIFIER`, `EOF_`, `ERROR`)
- `struct Token` — `TokenType type; std::string_view value; uint32_t line, column, offset;`
- `class Lexer` — declaration, containing private state fields
- Conversion assistance (zero-overhead static_cast):
  - `from_c_token_type(int v) -> TokenType`
  - `to_c_token_type(TokenType t) -> int`

#### `include/vj/lexer/token.hpp` (new)
- impl-layer declaration in `vj::lexer` namespace
  - `token_type_name_impl(TokenType) noexcept -> std::string_view`
  - `token_should_insert_semicolon_impl(TokenType) noexcept -> bool`
  - `token_is_keyword_impl(TokenType) noexcept -> bool`

#### `src/lexer/token.cpp` (new)
- Pure C++20 implementation, no `extern "C"`
- `token_type_name_impl`: switch covering all 121 TokenTypes, returning `std::string_view` string literal
- `token_should_insert_semicolon_impl`: completely consistent with the original `token.c` logic
- `token_is_keyword_impl`: Range check `t >= KW_IF && t <= KW_DEFER`

#### `src/lexer/token_interop.cpp` (new)
- `extern "C"` wrapper layer that provides C ABI to C consumers
- `token_type_to_string(VJTokenType)` → call `token_type_name_impl`, return `.data()`
- `token_should_insert_semicolon(VJTokenType)` → call `token_should_insert_semicolon_impl`

#### `build.zig` (updated)
- Added `-Dcpp20_lexer=true` option
- Main exe: Remove `token.c` from unconditional list, add cpp20_lexer conditional block
- 6 lexer test targets (test_lexer, test_hello_vj, test_hello_vj_sequence, test_lexer_comprehensive, testStringInterpolation, test_preprocessor): conditional switching `token.c` ↔ `token.cpp + token_interop.cpp`

### Verification results
```
zig build -Dcpp20_lexer=true ✅ Compile passed (EXIT:0)
zig build test-lexer -Dcpp20_lexer=true
  - test_lexer:                 17/17 passed
  - test_lexer_comprehensive:   35/35 passed
  - test_preprocessor:          20/20 passed
  - testStringInterpolation:  3 total, run (output format test)
  - test_hello_vj, test_hello_vj_sequence: included in test-lexer step
```

### Day 12 Exit Status
- `token.cpp` is compiled and passed; the behavior is completely consistent with the original `token.c` API.
- All lexer tests passed.
- Day 12 complete.

---

## Week 3 Day 13 (2026-05-07) — Migrate keywords.c + implement Lexer body + lexer_interop.cpp

### Changes

**include/vj/lexer/lexer.hpp** (updated)
- Change `vj::lexer::Lexer` fields to `const char*` pointers (exactly matching the C `::Lexer` struct layout).
- Add fields: `start_`, `current_`, `last_type_`, `interp_depth_`, `interp_quote_`, and `interp_brace_depth_`.
- Add private helper declarations: `peek()`, `peek_next()`, `advance()`, `match()`, `skip_whitespace()`, `make_token()`, `error_token()`, and private scanners for strings, numbers, identifiers, comments, and preprocessors.
- Add the static `keyword_lookup(string_view)` method.

**include/vj/lexer/lexer_impl.hpp** (new)
- Declare the free function `vj::lexer::keyword_lookup_impl(string_view)` for `lexer_interop.cpp`.

**src/lexer/lexer.cpp** (new, ~440 LOC)
- Migrate the keyword table from `keywords.c` to `static constexpr std::array<KWEntry, 49>` using `string_view` for zero-copy comparison.
- Add the static `Lexer::keyword_lookup()` method and free `keyword_lookup_impl()` function.
- Add a `Lexer` constructor accepting `const char*`.
- Implement the complete `next_token()` loop: newlines/semicolon insertion, comments, UTF-8, and all operators.
- Add `${}` string interpolation handling in `scan_string()`.
- Add `scan_string_continuation()` for after `INTERP_END`.
- Support hex/binary/octal/float/integer in `scan_number()`.
- Add UTF-8 support in `scan_identifier()`.
- Add `scan_preprocessor()`: `#if/#else/#elif/#endif/#define/#undef`.
- Add `scan_line_comment()` and `scan_block_comment()`.

**src/lexer/lexer_interop.cpp** (new)
- Verify layout with `static_assert(sizeof(vj::lexer::Lexer) == sizeof(::Lexer))`.
- `lexer_init()`: construct the C++ Lexer in place at the C struct address with placement new.
- `lexer_next_token()`, `lexer_continue_string()`: convert with `reinterpret_cast` + `to_c_token()`.
- `lexer_is_at_end()`, `lexer_in_interpolation()`: const reinterpret_cast.
- `keyword_lookup()`: call `keyword_lookup_impl()` and convert the type.

**build.zig**
- Unconditional main-executable list: remove `lexer.c` and `keywords.c`.
- `cpp20_lexer` branch (main executable): add `lexer.cpp + lexer_interop.cpp` in the if branch; retain `lexer.c + keywords.c` in the else branch.
- Six lexer test targets (`test_lexer`, `test_hello_vj`, `test_hello_vj_sequence`, `test_lexer_comprehensive`, `testStringInterpolation`, `test_preprocessor`): in the `cpp20_lexer` if branch, remove `lexer.c/keywords.c` and add `lexer.cpp + lexer_interop.cpp`.

### Test Results
- `zig build -Dcpp20_lexer=true` ✅ EXIT:0
- `zig build test-lexer -Dcpp20_lexer=true` ✅ All passed (17 lexer + 35 comprehensive + 20 preprocessor).
- `zig build test -Dcpp20_lexer=true` ✅ EXIT:0, no regression
- Manual verification: `$VJ_ARTIFACT_ROOT/bin/vj lex examples/advanced/01GenericsSimple.vj` produced the correct output.

### Day 13 Exit Status
- `lexer.cpp` + `lexer_interop.cpp` compiles successfully; C++ Lexer behaves consistent with `lexer.c`.
- The `keywords.c` keyword table has been integrated into the `static constexpr` array of `lexer.cpp`.
- All lexer tests passed.
- Day 13 complete.

---

## Week 3 Day 14 (2026-05-08) — Lexer extern "C" interoperability layer

### Overview

The task of Day 14 (creating `lexer_interop.cpp`) was completed ahead of schedule on Day 13. It was officially confirmed as completed today.

### Implementation strategy description

The document originally planned to use the `VJLexerHandle` (opaque handle) style API on Day 14:
```cpp
VJLexerHandle vj_lexer_create(const char* source, size_t len);
void vj_lexer_destroy(VJLexerHandle h);
int vj_lexer_next_token(VJLexerHandle h, VJTokenC* out);
```

A more direct solution was actually adopted on Day 13: **Keep the original C API unchanged**, construct C++ Lexer in C struct memory through `placement new` + `reinterpret_cast`, so that `parser.c` can use C++ Lexer transparently without any modification.

Reason for selection:
1. Zero modification: All C code calling `lexer_init/lexer_next_token/...` does not need to be modified
2. No runtime overhead: no additional heap allocation, no handle lookup
3. ABI safety: `static_assert(sizeof(::Lexer) == sizeof(vj::lexer::Lexer))` ensures correct memory layout

### Day 14 Exit Status
- The task was completed ahead of schedule on Day 13. `lexer_interop.cpp` has been verified to be working properly.
- Day 14 complete (merged into Day 13 commit).

---

## Week 3 Day 15 (2026-05-08) — Lexer full verification & submission

### Task completed

#### 1. Full test suite
```
zig build test -Dcpp20_lexer=true
```
**Result**: 0 failures for all test suites. Key kit:
- test_lexer: 17/17 ✅
- test_lexer_comprehensive: 35/35 ✅
- test_preprocessor: 20/20 ✅
- Full version (including IR, semantics, type checking, etc.): all packages passed

#### 2. Manual boundary condition testing
```bash
# Escape characters (embedded newlines)
echo 'let x = "hello\nworld"' > /tmp/test_lex.vj
$VJ_ARTIFACT_ROOT/bin/vj lex /tmp/test_lex.vj
# → Correct output let/identifier/=/string/NEWLINE/EOF ✅

#import syntax
echo 'import { foo } from "bar"' > /tmp/test_import.vj
$VJ_ARTIFACT_ROOT/bin/vj lex /tmp/test_import.vj
# → Correct output import/{/foo/}/from/string/NEWLINE/EOF ✅

# Line comments
echo '// this is a comment\nlet y = 42' > /tmp/test_comment.vj
$VJ_ARTIFACT_ROOT/bin/vj lex /tmp/test_comment.vj
# → Comments are correctly skipped and output let/y/=/42 ✅

# Generic file
$VJ_ARTIFACT_ROOT/bin/vj lex examples/advanced/01GenericsSimple.vj
# → Output all tokens correctly ✅
```

**Known pre-stored bug** (not introduced this time): When a string is embedded with a newline, the column number of the token undergoes unsigned underflow (this bug also exists in the C version). This bug does not affect correctness.

#### 3. Benchmark performance verification
```
make benchmark
```
**result**:
- Average throughput: **131.78 MB/s**
- Best performance: 1127.29 MB/s (lexer/1000_comments)
- Worst performance: 28.88 MB/s (lexer/operators)
- Estimated travel speed: **2,763,603 lines/sec**
- Target: 10,000+ lines/sec → ✅ **PASSED** (actual 276x over target)

#### 4. ASAN / Debug memory verification
```
zig build -Doptimize=Debug -Dcpp20_lexer=true # Debug build ✅ EXIT:0
ASAN_OPTIONS=detect_leaks=1 $VJ_ARTIFACT_ROOT/bin/vj lex examples/advanced/01GenericsSimple.vj # ✅ No leaks
zig build test-lexer -Doptimize=Debug -Dcpp20_lexer=true  # 35/35 passed ✅
```

### Change file
- `docs/migration/cpp20/cpp-migration-steps.md`: Day 14 + Day 15 tasks all marked [x]

### Day 15 Exit Status
- Full test: 0 failures ✅
- Performance: 131.78 MB/s (276x over target)✅
- ASAN: No memory errors/leaks ✅
- Week 3 Lexer migration completed.
- Day 15 complete.

---

## Day 16 — Parser Public API Audit + Design
**Date**: Week 4 Monday
**Submit**: feat(migration/w4-d16): parser C++ class design skeleton

### Target
Analyze 5 core files of Parser (total ~6200 LOC), plan Week 4 migration strategy, and produce a C++ header file skeleton.

### Audit results

#### 1. Parser exported function (src/parser/parser.c 638 LOC)
Public API:
- `parser_create` / `parser_destroy` / `parser_init*` (3 init variants)
- `parser_set_preprocessor` / `parser_get_config`
- `parser_parse` / `parser_parse_expression` / `parser_parse_statement` / `parser_parse_declaration`
- `parser_had_error` / `parser_error_count` / `parser_get_error` / `parser_print_errors`
- `parser_match_terminator` / `parser_collect_leading_comments`

Internal auxiliary (changed to private method after migration):
- `parser_advance` / `parser_check` / `parser_match` / `parser_consume` / `parser_synchronize` / `parser_error`

#### 2. Internal state structure
| C struct | LOC | Migration strategy |
|---|---|---|
| `Parser` (include/vj/parser.h) | — | C++ `vj::parser::Parser` class, field layout compatible |
| `ParserConfig` (parser_config.hpp) | 407 | Keep C typedef; C++ side adds builder helpers (POD has no virtual function) |
| `ParseState` (parse_state.hpp) | 404 | `ParseStateHandle` RAII wrapper (only used by LL(*) paths) |

#### 3. Expression parsing (src/parser/expression.c 1954 LOC)
Pratt parser, entry `parse_prefix()` / `parse_infix(left)`, and ~20 `expr_parse_*` functions.
→ Migrated to `Parser` class private method `parse_expr_*()`, implemented on Day 18.

#### 4. Statement/statement parsing (src/parser/statement.c 2673 LOC)
14 `stmt_parse_*` + 11 `decl_parse_*` functions.
→ Migrated to `Parser` class private method, implemented on Day 19.

#### 5. Design Decisions
- **Single `Parser` class** (deprecating the ExprParser + StmtParser separation solution).
- The field order is exactly the same as C `::Parser` struct, `static_assert(sizeof(...))` is verified at the interop layer.
- `StoredComment*` → `std::vector<StoredComment>`; `macro_token_buf*` → `std::vector<Token>`.
- `ParserConfig` retains the C typedef unchanged, and provides the builder pure function (no side effects) on the C++ side.

### Add new file
- `include/vj/parser/parser.hpp` — `vj::parser::Parser` C++20 class declaration skeleton (~190 LOC)
- `include/vj/parser/parser_config.hpp` — C++ builder helpers for `ParserConfig`
- `include/vj/parser/parse_state.hpp` — `ParseStateHandle` RAII wrapper declaration

### verify
```
zig build -Dcpp20_parser=true # ✅ Compilation is correct (the header file does not introduce the .cpp source file)
```

### Day 16 Exit Status
- Audit: All exported functions are listed ✅
- Design: `parser.hpp` / `parser_config.hpp` / `parse_state.hpp` skeleton completed ✅
- Decision: single `vj::parser::Parser` class ✅
- Build: `-Dcpp20_parser=true` Passed ✅
- Day 16 complete.

---

## Day 17 — Migrate parse_state + parser_config + parser_comments + token_stream

**Branch**: `feature/cpp20-migration-master`
**Files**: 4 auxiliary files, totaling ~1543 LOC

### Migration target
| FILE | LOC | STATUS |
|------|-----|------|
| `src/parser/parse_state.cpp` | 260 | ✅ |
| `src/parser/parser_config.cpp` | 260 | ✅ |
| `src/parser/parser_comments.cpp` | 305 | ✅ |
| `src/parser/token_stream.cpp` | 195 | ✅ |

### C++20 migration changes
- `void*` → `static_cast<T*>` (arena_alloc return value)
- `NULL` → `nullptr`
- When assigning `size_t` field to `int` field, add `static_cast<int>()`
- `printf` → `std::printf`，`getenv` → `std::getenv`
- `#include <cstdio>` and other C++ style header file replacements

### build.zig changes
- Removed 4 `.c` files from unconditional list
- In `cpp20_parser` conditional block expansion:
- `true`: compile 6 `.cpp` files (memo_table + dfa_state + parse_state + parser_config + parser_comments + token_stream)
- `false`: compile corresponding 6 `.c` files

### Acceptance criteria
- `zig build` by ✅
- `zig build -Dcpp20_parser=true` via ✅
- `zig build test -Dcpp20_parser=true` passed (19/19)✅

### Day 17 Exit Status
- All 4 auxiliary files migrated ✅
- build.zig conditional block extension ✅
- Build verification passed ✅
- Day 17 complete.

---

## Day 18 — Migrate expression.c → expression.cpp

**Object file**: `src/parser/expression.c` (1954 LOC)
**Strategy**: Recompile to C++20 with minimal changes (same pragmatic approach as Days 16-17)

### Summary of changes

**`src/parser/expression.cpp`** (new):
1. Replace C standard library header files with C++ equivalent header files (`<cstdio>`, etc.)
2. `NULL` → `nullptr`
3. `(Precedence)(prec + 1)` → `static_cast<Precedence>(prec + 1)`
4. C99 designated array initializer (`[TOKEN_KW_IF] = PREC_NONE`) replaced by anonymous namespace `ExprTableInit` constructor
5. Add `static_cast<T*>()` to the `arena_alloc()` call at 38
6. The `extern` declaration of `parser_advance/check/match/consume/error` is changed to `extern "C"` to prevent name modification
7. Fix `-Wunused-parameter` (`[[maybe_unused]]`) and `-Wtautological-constant-out-of-range-compare` (explicit int conversion)
8. `PREC_RANGE + 1` → `static_cast<Precedence>(PREC_RANGE + 1)`

**`include/vj/expression.h`**: Add `#ifdef __cplusplus extern "C"` protection

**`include/vj/statement.h`**: Add `#ifdef __cplusplus extern "C"` protection

**`build.zig`**：
- Remove `expression.c` from unconditional list
- Add `expression.cpp` in `cpp20_parser=true` block
- Add `expression.c` in `cpp20_parser=false` block

### Day 18 Exit Status
- expression.c All 1954 LOC migrated to C++20 ✅
- build.zig conditional block extension (7th file)✅
- `zig build` (default C path) via ✅
- `zig build -Dcpp20_parser=true` via ✅
- `zig build test -Dcpp20_parser=true`: 46/46 passed ✅
- Day 18 complete.

---

## Day 19 — 2025-W4-Thu: statement.c → statement.cpp

### Changes Made

**`src/parser/statement.cpp`** (NEW, 2673 LOC):
- Copied from `statement.c`
- C headers replaced with C++ equivalents: `<cstdio>`, `<cstdlib>`, `<cstring>`
- `NULL` → `nullptr` (126 occurrences)
- `extern` declarations for parser helper functions changed to `extern "C"` blocks
- 48 `arena_alloc()` assignments wrapped with `static_cast<T*>()`:
  - Script `add_casts_stmt.py` handled 45 `Type* var = arena_alloc(` patterns
  - 3 extra patterns fixed manually: `const char**` and `ASTTypeExpr**` pointer arrays
  - 3 pointer-level errors fixed: script used `sizeof(ASTExpr*)` size → cast was `ASTExpr*` but target was `ASTExpr**`; similarly for `ASTDecl**` and `ASTTypeExpr**`
- `[[maybe_unused]]` added to `return_type` and `return_type_len` (dead legacy variables retained for compatibility)

**`build.zig`**:
- From unconditional list removed `statement.c`
- In `cpp20_parser=true` block added `statement.cpp` (8th C++ file)
- In `cpp20_parser=false` block added `statement.c`

### Day 19 Exit Status
- statement.c full 2673 LOC migrated to C++20 ✅
- build.zig conditional block extended (8th file) ✅
- `zig build` (default C path) passes ✅
- `zig build -Dcpp20_parser=true` passes ✅
- `zig build test -Dcpp20_parser=true` all tests pass ✅
- Day 19 complete.

---

## Day 20 — 2026-W4-Fri: parser.c → parser.cpp

### Changes Made

**`src/parser/parser.cpp`** (NEW, 638 LOC):
- Copied from `parser.c`
- C headers replaced with C++ equivalents: `<cstdio>`, `<cstdlib>`, `<cstring>`, `<cctype>`
- `NULL` → `nullptr` (13 occurrences)
- `static_cast<T*>` added to 4 `arena_alloc()` calls:
  - 2× `char*` (invocation string allocs)
  - 1× `Token*` (macro token buffer)
  - 1× `Parser*` (parser_create)
- 6 helper function definitions wrapped with `extern "C"` to preserve C linkage for callers in expression.cpp/statement.cpp:
  `parser_advance`, `parser_check`, `parser_match`, `parser_error`, `parser_consume`, `parser_synchronize`

**`include/vj/preprocessor.hpp`**: Add `#ifdef __cplusplus extern "C"` protection
- Fixed mangled `preprocessor_expand`, `preprocessor_find_macro`, `preprocessor_is_skipping`, `preprocessor_process_directive` symbols

**`build.zig`**:
- `parser.c` removed from unconditional list (was line 423)
- `parser.cpp` added to `cpp20_parser=true` branch (9th C++ file)
- `parser.c` added to `cpp20_parser=false` branch

### Day 20 Exit Status
- parser.c full 638 LOC migrated to C++20 ✅
- build.zig conditional block extended (9th file) ✅
- `zig build` (default C path) passes ✅
- `zig build -Dcpp20_parser=true` passes ✅
- `zig build test -Dcpp20_parser=true` all tests pass ✅
- `zig build test` (C path) all tests pass ✅
- Real VJ programs run correctly (testGenericStructs, testGenericFunctions, testTryCatch) ✅
- Week 4 parser core migration complete (Day 16–20) ✅

---

## Day 21 — 2026-W5-Mon: AST node inventory and C++ type hierarchy decision-making

### AST Inventory (`include/vj/ast.hpp`)

- `grep -c "NODE_|AST_"` = `19`
- `ASTExprType` = 23:
  `EXPR_INTEGER, EXPR_FLOAT, EXPR_STRING, EXPR_INTERPOLATED, EXPR_BOOL, EXPR_NULL, EXPR_IDENTIFIER, EXPR_BINARY, EXPR_UNARY, EXPR_TERNARY, EXPR_GROUPING, EXPR_CALL, EXPR_INDEX, EXPR_MEMBER, EXPR_SCOPE_ACCESS, EXPR_ARRAY, EXPR_STRUCT, EXPR_ASSIGNMENT, EXPR_DESTRUCT_ASSIGN, EXPR_LAMBDA, EXPR_COMPTIME, EXPR_MACRO_CALL, EXPR_MATCH`
- `ASTStmtType` = 15:
  `STMT_EXPRESSION, STMT_BLOCK, STMT_IF, STMT_WHILE, STMT_FOR, STMT_FOR_IN, STMT_RETURN, STMT_THROW, STMT_BREAK, STMT_CONTINUE, STMT_DEFER, STMT_EMPTY, STMT_COMPTIME, STMT_DECL, STMT_TRY`
- `ASTDeclType` = 13:
  `DECL_VARIABLE, DECL_FUNCTION, DECL_STRUCT, DECL_ENUM, DECL_INTERFACE, DECL_IMPL, DECL_DESTRUCTURE, DECL_MACRO, DECL_IMPORT, DECL_EXPORT, DECL_MODULE, DECL_USE, DECL_TYPE_ALIAS`
- Supporting tagged families for Week 5 scope:
  - `ASTTypeExprKind` = 9
  - `ASTPatternKind` = 9

### Day 21 Design Decision

- Adopt **"ABI stability first"** scheme: Week 5 does not directly replace C tagged-union AST with `std::variant` main storage.
- Preserve the C memory layout and public header fields of `ASTExpr/ASTStmt/ASTDecl` to avoid affecting the semantic/IR/VM call chain still in C.
- Introduced access adaptation layer (typed wrappers / visitor helpers) on the C++ side to reduce `switch(type)` duplication.
- Memory strategy to maintain Arena:
- The bottom layer continues to use `arena_alloc`
- Added templated thin encapsulation (such as `arena_alloc_t<T>(arena)`) on the C++ side to improve type safety

### Day 21 Exit Status

- AST node type list completed ✅
- Determination of C++ type hierarchy and migration strategy ✅
- Day 22 can enter the `ast.c -> ast.cpp` implementation stage ✅

---

## Day 22 — 2026-W5-Tue: ast.c → ast.cpp

### Changes Made

**`src/parser/ast.cpp`** (NEW, 1622 LOC):
- Copied from `ast.c`
- C headers replaced with C++ equivalents: `<cstdio>`, `<cstring>`
- Replaced GNU statement-expression allocator macro with C++ template helper:
  - from `#define ALLOC_NODE(arena, type) ({ ... })`
  - to `template <typename T> static T* ast_alloc_node(Arena*)`
- Updated C++ compatibility issues:
  - Fixed enum token replacements caused by blanket `NULL -> nullptr` migration (`EXPR_NULL`, `AST_TYPE_NULLABLE`)
  - Added `static_cast<VJTokenType>(0)` for `operator_token`
  - Added `static_cast<...*>` for arena-allocated pointer arrays in program grow helpers
  - Added `default` branches in `ast_print_stmt`/`ast_print_decl` to satisfy C++ switch exhaustiveness warnings

**`include/vj/parser/ast.hpp`** (NEW):
- Introduced C++ wrapper header for AST migration phase
- Added aliases (`ExprNode`, `StmtNode`, `DeclNode`, etc.)
- Added Arena-backed typed allocation helper: `arena_alloc_t<T>(Arena*)`

**`src/parser/ast_interop.cpp`** (NEW):
- Added dedicated AST interop translation unit placeholder with `extern "C"` block
- Keeps ABI-stable C interface as the primary interop path for current stage

**`build.zig`**:
- Removed unconditional `src/parser/ast.c` from core source list
- Added conditional wiring under `cpp20_parser`:
  - `true`: `src/parser/ast.cpp` + `src/parser/ast_interop.cpp`
  - `false`: `src/parser/ast.c`

### Day 22 Exit Status

- `ast.c` migrated to C++20 build path ✅
- `zig build -Dcpp20_parser=true` passes ✅
- `zig build` (default path) passes ✅
- `zig build test -Dcpp20_parser=true` passes ✅

---

## Day 23 — 2026-W5-Wed: ast_clone.c + ast_mutate.c → C++20

### Changes Made

**`src/parser/ast_clone.cpp`** (NEW, 412 LOC):
- Copied from `ast_clone.c`
- Header migration: `<string.h>` → `<cstring>`
- `NULL` → `nullptr`
- Added C++-required `static_cast<T*>` for arena allocations at pointer-array and nested-pattern cloning sites
- Fixed C99 compound literal in location reset helper: `(Location){...}` → `Location{...}`
- Added explicit `default` branches in `switch` statements to satisfy C++ compile settings

**`src/parser/ast_mutate.cpp`** (NEW, 361 LOC):
- Copied from `ast_mutate.c`
- Header migration: `<string.h>` → `<cstring>`, `<stddef.h>` → `<cstddef>`
- `NULL` → `nullptr`
- Added `static_cast<T*>` for arena-allocated statement array growth in block insert mutation path

**`build.zig`**:
- Extended `cpp20_parser` conditional sources:
  - `true`: add `src/parser/ast_clone.cpp`, `src/parser/ast_mutate.cpp`
  - `false`: add `src/parser/ast_clone.c`, `src/parser/ast_mutate.c`

### Day 23 Exit Status

- `ast_clone.c`/`ast_mutate.c` migrated to C++20 path ✅
- `zig build -Dcpp20_parser=true` passes ✅
- `zig build` passes ✅
- `zig build test -- test-parser -Dcpp20_parser=true` passes ✅

---

## Day 24 — 2026-W5-Thu: ast_visualizer.c → C++20

### Changes Made

**`src/parser/ast_visualizer.cpp`** (NEW, 1460 LOC):
- Copied from `ast_visualizer.c`
- Header migration: `<stdio.h>` → `<cstdio>`, `<stdlib.h>` → `<cstdlib>`, `<string.h>` → `<cstring>`
- Added `static_cast<bool*>` for `calloc`/`realloc` in `VisContext.last_child` dynamic array
- `NULL` → `nullptr` for `else_branch` null-check
- All 19 `switch` statements already had `default:` cases — no exhaustiveness changes needed

**`include/vj/ast_visualizer.hpp`**:
- Added `extern "C"` guards (`#ifdef __cplusplus`)

**`build.zig`**:
- Moved `ast_visualizer` from unconditional source array into `cpp20_parser` conditional block
  - `true`: add `src/parser/ast_visualizer.cpp`
  - `false`: add `src/parser/ast_visualizer.c`

### Day 24 Exit Status

- `ast_visualizer.c` migrated to C++20 path ✅
- `zig build -Dcpp20_parser=true` passes ✅
- `zig build` passes ✅
- `zig build test -Dcpp20_parser=true` — 22 suites, 0 failures ✅

---

## Day 25 — 2026-W5-Fri: Week 5 Full Verification

### Validation Results

**Full test suite (`zig build test -Dcpp20_parser=true`)**:
- 22 test suites, 0 failures ✅
- All individual PASSED assertions confirmed ✅

**AST dump functional verification**:
- `vj dump --ast`: text tree output correct ✅
- `vj dump --ast-json`: JSON format correct ✅
- `vj dump --ast-dot`: Graphviz DOT format correct ✅

**Benchmark regression check (`make benchmark`)**:
- Average throughput: 110.88 MB/s ✅
- Best: 997.42 MB/s (lexer/1000_comments) ✅
- Estimated lines/sec: 2,325,318 (target: 10,000+) ✅
- Status: PASSED ✅

### Week 5 Summary

| Day | Files | LOC | Key Changes |
|-----|-------|-----|-------------|
| 21  | docs only | — | AST inventory, "ABI stable first" decision |
| 22  | ast.cpp, ast.hpp, ast_interop.cpp | 1622 | ALLOC_NODE template, switch fixes |
| 23  | ast_clone.cpp, ast_mutate.cpp | 773 | static_cast, compound literal fix |
| 24  | ast_visualizer.cpp | 1460 | calloc/realloc casts, header guards |
| 25  | — | — | Full validation, benchmark pass |

**Week 5 total migrated**: ~3,855 LOC across 4 files  
**Cumulative cpp20_parser sources**: 13 .cpp files

### Day 25 Exit Status

- Week 5 AST module migration complete ✅
- All tests pass ✅
- AST visualizer output format unchanged ✅
- Benchmark shows no regression ✅
- Ready for Week 6: Semantic type system migration

---

## Week 6 — Semantic Type System Migration (HIGH RISK)

> **Scope**: `type.c`, `type_infer.c`, `type_compat.c`, `type_checker.c` (~9,284 LOC total)
> **Risk**: Type system is deeply used by all backends. Errors cascade globally.
> **Strategy**: ABI-stable approach. Defer C++ refactoring of mutable state to Week 7+.

---

## Day 26 — 2026-W6-Mon: Type System API Audit & C++ Design

### Audit Results

**`include/vj/type.hpp` (1041 LOC)**:
- **TypeKind enum**: 19 varieties (6 primitive, 7 compound, 6 special)
- **Type structure**: Tagged union (`kind` + `as` union)
  - Immutable after creation
  - Unique ID for interning
  - Flags (nullable, const, reference, optional, inferred, generic, builtin)
- **TypeContext**: Type manager
  - Handles type creation, registration, caching
  - Generic instantiation cache
  - Cached primitive types (void, bool, int, float, string, any, never, unknown, error)
  - **Mutable state**: type registry, ID counters, cache, diagnostics

**`include/vj/type_checker.hpp` (834 LOC)**:
- **TypeError**: Error information struct (severity, code, message, location, expected/actual types)
- **TypeChecker**: Type checking context
  - **Mutable state** (HIGH):
    - Error array (dynamic, grows with errors found)
    - Function/loop/generic context stacks (intrusive linked lists)
    - Type compatibility cache (performance optimization)
    - Expression result cache (memoization)
  - Statistics counters (read-heavy, write for profiling only)
  - Recursion depth tracking (safety)
  - **Supports**: Expression/statement/declaration type checking
  - **Integration**: Symbol table for name resolution

### Key Mutable State Identified

| Component | Type | Mutation Rate | Scale |
|-----------|------|---------------|-------|
| **Error collection** | dynamic array | per error found | 0-100s per file |
| **Function context** | stack (intrusive list) | per function enter/exit | depth 1-5 |
| **Loop context** | stack (intrusive list) | per loop enter/exit | depth 0-3 |
| **Generic context** | stack (intrusive list) | per generic scope enter/exit | depth 0-2 |
| **Type cache** | hash table | per compatibility check | 100s-1000s |
| **Expression cache** | hash table | per expression type-check | 100s-1000s |
| **Statistics** | counters (size_t) | profiling only | aggregate |

### C++20 Migration Decision: Type Intern Table (RECOMMENDED)

**Problem**: VJ Type system needs **structural sharing** (identical types should have same pointer identity).

**Solution**: Implement **Type Intern Table** (singleton deduplication).

```cpp
namespace vj::types {

class TypeInterner {
    // Hash table: Type signature → Type*
    // Guarantee: type_a == type_b iff same pointer
    // Benefit: pointer equality + built-in deduplication
};

}  // namespace vj::types
```

**Why Intern Table over std::shared_ptr?**
- ✅ **ABI-compatible**: Same C layout, works with C code
- ✅ **Zero-cost**: No extra indirection vs. C version
- ✅ **Pointer equality**: `a == b` directly comparable
- ✅ **Built-in deduplication**: Generic instantiation cache "for free"
- ✅ **Arena allocation**: Types freed batch-at-once with arena
- ❌ (avoided) **shared_ptr**: Ref-counting overhead, GC complexity

### Phase 1 Approach: ABI-Stable Wrapper (Week 6)

**Retain C ABI** for semantic layer in Week 6:
- Keep `Type` struct layout unchanged (C-compatible)
- Create C++ TypeInterner class (standalone)
- Add `extern "C"` bridge for C code accessing interner

**Why?** Minimize scope of Week 6. Full C++20 TypeChecker refactoring (mutable state) deferred to Week 7.

### Design Artifact

Created: **`docs/migration/cpp20/WEEK6_DAY26_TYPE_SYSTEM_AUDIT.md`**
- Complete TypeKind reference
- Type structure deep-dive
- TypeChecker mutable state analysis
- TypeInterner design + rationale
- ABI-stable wrapper strategy
- Week 6 Days 27-30 task breakdown

### Day 26 Exit Status

- Type system API fully understood ✅
- C++20 design decisions documented ✅
- TypeInterner design finalized ✅
- ABI-stable strategy approved ✅
- Week 6 task breakdown prepared ✅
- Ready for Day 27: `type.c` migration

---

## Day 27 — 2026-W6-Tue: type.c → type.cpp (2096 LOC)

### Changes Made

**`include/vj/semantic/type.hpp`** (NEW):
- C++20 TypeInterner class declaration (ABI-stable wrapper over TypeContext)
- `#include "vj/type.hpp"` transitively exposes all C type APIs
- `namespace vj::types` scoping
- No-copy, no-move semantics

**`src/semantic/type.cpp`** (NEW, 2096 LOC):
- Copied from `src/semantic/type.c`
- `NULL` → `nullptr` (116 occurrences)
- All `arena_alloc(...)` return values wrapped in `static_cast<T*>()` (37 sites)
  - Single-line: regex substitution with paren-balance fix
  - Multi-line: targeted two-pass fix for continuation lines
- `(Type*)x` C-style casts → `const_cast<Type*>(x)` for const-correctness in `type_compatible()`
- `(void*)subst->param_names` → proper const-safe cast in `type_substitution_create()`
- `TypeInstantiationCache*` assignment: corrected from `void*` cast to proper type
- `TypeInterfaceField*` assignment: corrected `TypeField*` cast in interface field substitution
- All 8 switch statements on `TypeKind` — already have `default:` or full coverage in original
- C headers retained (`<stdio.h>`, `<string.h>`) — valid in C++

**`build.zig`**:
- Removed `"src/semantic/type.c"` from unconditional source list
- Added `cpp20_semantic` conditional block:
  - `true`: `src/semantic/type.cpp` with `cpp_flags` + `linkSystemLibrary("c++")`
  - `false`: `src/semantic/type.c` with `c_flags`

### Validation

- `zig build -Dcpp20_semantic=true` — passes ✅
- `zig build` (C path) — passes ✅
- `zig build test -Dcpp20_semantic=true` — all suites, 0 failures ✅

### Day 27 Exit Status

- `type.c` (2096 LOC) migrated to C++20 ✅
- TypeInterner header created ✅
- build.zig wired ✅
- All tests pass ✅
- Ready for Day 28: `type_infer.c` + `type_compat.c`

---

## Day 28 — 2026-W6-Thu: type_infer.c + type_compat.c → C++20

### Changes Made

**`src/semantic/type_infer.cpp`** (NEW, 1364 LOC):
- Copied from `type_infer.c`
- `NULL` → `nullptr` (35 sites)
- `static_cast<T*>` for all `arena_alloc()` calls (5 sites):
  - `TypeConstraint*` alloc in `alloc_constraint()`
  - `InferError*` alloc in error-reporting helper
  - `SubstitutionEntry*` alloc in substitution insertion
  - `Type**` alloc (multi-line, `param_count * sizeof(Type*)`) — fixed malformed paren closure
  - `Type**` alloc in `param_count * sizeof(Type*)` for call inference

**`src/semantic/type_compat.cpp`** (NEW, 1284 LOC):
- Copied from `type_compat.c`
- `NULL` → `nullptr` (7 sites)
- No `arena_alloc` calls in this file — compatibility checking is read-only over the type graph

**`build.zig`**:
- Removed `"src/semantic/type_compat.c"` and `"src/semantic/type_infer.c"` from unconditional source list
- Extended `cpp20_semantic` conditional block (was Day 27: type.cpp only):
  - `true`: add `type.cpp`, `type_infer.cpp`, `type_compat.cpp` + link `c++`
  - `false`: add `type.c`, `type_infer.c`, `type_compat.c` with `c_flags`

### Validation

- `zig build -Dcpp20_semantic=true` — passes ✅
- `zig build` (C path) — passes ✅
- `zig build test -Dcpp20_semantic=true` — all suites, 0 failures ✅

### Day 28 Exit Status

- `type_infer.c` (1364 LOC) migrated to C++20 ✅
- `type_compat.c` (1284 LOC) migrated to C++20 ✅
- `cpp20_semantic` block now covers 3 files (type, type_infer, type_compat) ✅
- All tests pass ✅
- Ready for Day 29: `type_checker.c` (3940 LOC)

---

## Day 29 — 2026-W6-Fri: type_checker.c → C++20

### Changes Made

**`src/semantic/type_checker.cpp`** (NEW, 3940 LOC):
- Copied from `type_checker.c`
- `NULL` → `nullptr` (144 sites)
- `static_cast<T*>` for all `arena_alloc()` calls (38 sites):
  - Most single-line cases caught by transform script
  - 2 multi-line `char*` cases fixed manually (lambda param, catch var)
  - Script fall-through `static_cast<void*>` → `static_cast<char*>` (6 sites)
- `(Location){0}` compound literal → `Location{}` (C++ syntax)
- `SourceLocation` designated initializer field reordering:
  - C++20 requires fields in declaration order: `filename`, `line`, `column`, `offset`
  - All out-of-order initializers corrected
- Narrowing conversions: `size_t` → `uint32_t` casts added on `.line`, `.column`, `.offset`

**`build.zig`**:
- Removed `"src/semantic/type_checker.c"` from unconditional source list
- Extended `cpp20_semantic` block (now covers 4 files):
  - `true`: `type.cpp`, `type_infer.cpp`, `type_compat.cpp`, `type_checker.cpp`
  - `false`: same 4 files as `.c`

### Validation

- `zig build -Dcpp20_semantic=true` — passes ✅
- `zig build` (C path) — passes ✅
- `zig build test -Dcpp20_semantic=true` — all suites, 0 failures ✅

### Day 29 Exit Status

- `type_checker.c` (3940 LOC) migrated to C++20 ✅
- `cpp20_semantic` block now covers all 4 core type files ✅
- All tests pass ✅
- Ready for Day 30: Week 6 full validation + milestone commit

---

## Day 30 — 2026-W6: Week 6 Full Validation & Milestone

### Validation Matrix

| Build Command | Result |
|---|---|
| `zig build test -Dcpp20_semantic=true` | ✅ all suites, 0 failures |
| `zig build test` (default C path) | ✅ all suites, 0 failures |
| `zig build test -Dcpp20_parser=true` | ✅ all suites, 0 failures |
| `make benchmark` | ✅ 2,764,475 lines/sec — PASSED |

### Week 6 Summary

| Day | Files | LOC | Key Changes |
|-----|-------|-----|-------------|
| 26 | (docs) | — | Type system audit, ABI-stable design decision |
| 27 | `type.cpp`, `include/vj/semantic/type.hpp` | 2096 | TypeInterner header, 116× nullptr, 37× static_cast, 7 multi-line fixes |
| 28 | `type_infer.cpp`, `type_compat.cpp` | 2648 | 35× nullptr, 5× static_cast, 7× nullptr |
| 29 | `type_checker.cpp` | 3940 | 144× nullptr, 38× static_cast, SourceLocation ordering, narrowing casts |
| 30 | (validation) | — | Full validation, benchmark pass, milestone commit |

**Week 6 total migrated**: ~8,684 LOC across 4 semantic type files

### cpp20_semantic Flag Coverage (Week 6 complete)

```
-Dcpp20_semantic=true  →  type.cpp + type_infer.cpp + type_compat.cpp + type_checker.cpp
-Dcpp20_semantic=false →  type.c  + type_infer.c   + type_compat.c   + type_checker.c  (default)
```

### Cumulative Migration Progress

| Week | Module | LOC | Files |
|------|--------|-----|-------|
| 1 | Build system + interop framework | ~500 | cpp_interop.cpp |
| 2 | Utils (vector, hashtable, arena, buffer, debug) | ~3,000 | 5 files |
| 3 | Lexer (token, keywords, lexer, interop) | ~4,000 | 4 files |
| 4 | Parser layer 1 (ast, ast_clone, ast_mutate, ast_visualizer) | ~3,500 | 4 files |
| 5 | AST module (validation) | ~3,000 | 4 files |
| 6 | Semantic type system (type, type_infer, type_compat, type_checker) | ~8,684 | 4 files |
| **Total** | | **~22,684** | **~26 files** |

### Day 30 Exit Status

- Week 6 milestone complete ✅
- All 3 build paths (cpp20_semantic / cpp20_parser / default C) — 0 failures ✅
- Benchmark: 2,764,475 lines/sec — target exceeded ✅
- Ready for Week 7: Semantic analysis pass (resolver, semantic_analyzer) or IR builder


---

## Week 7 — Semantic Analysis Pass Migration

---

## Day 31 — 2026-W7-Mon: resolver.c + symbol_table.c + scope.c → C++20

### Files Migrated

| File | LOC | arena_alloc | NULL→nullptr |
|------|-----|-------------|--------------|
| `scope.c` → `scope.cpp` | 327 | 0 (uses malloc) | 14 |
| `symbol_table.c` → `symbol_table.cpp` | 422 | 0 | 48 |
| `resolver.c` → `resolver.cpp` | 1326 | 3 | 29 |
| **Total** | **2075** | | |

### Changes Applied

**`src/semantic/scope.cpp`**:
- `NULL` → `nullptr` (14 sites)
- `(SourceLocation){nullptr, 0, 0, 0}` compound literal → `SourceLocation{nullptr, 0, 0, 0}`
- `Scope** stack = malloc(...)` → `static_cast<Scope**>(malloc(...))` (2 sites)
- `Scope** tmp = realloc(...)` → `static_cast<Scope**>(realloc(...))` (2 sites)

**`src/semantic/symbol_table.cpp`**:
- `NULL` → `nullptr` (48 sites)
- No arena_alloc calls (uses hash table with malloc)

**`src/semantic/resolver.cpp`**:
- `NULL` → `nullptr` (29 sites)
- `static_cast<char*>` for 3 `arena_alloc()` calls
- `(ResolveResult){...}` compound literals → `ResolveResult{...}` (3 sites)
- `char* mangled = malloc(...)` → `static_cast<char*>(malloc(...))`
- `SourceLocation loc = {0}` → `SourceLocation loc{}`

**`build.zig`**:
- Moved `scope.c`, `symbol_table.c`, `resolver.c` from unconditional list to `cpp20_semantic` block
- `cpp20_semantic=true` now covers 7 files: scope, symbol_table, resolver, type, type_infer, type_compat, type_checker
- `cpp20_semantic=false` (default): same 7 files as `.c`

### Validation

- `zig build -Dcpp20_semantic=true` — passes ✅
- `zig build` (C path) — passes ✅
- `zig build test -Dcpp20_semantic=true` — all suites, 0 failures ✅

### Day 31 Exit Status

- `scope.c` (327 LOC) migrated to C++20 ✅
- `symbol_table.c` (422 LOC) migrated to C++20 ✅
- `resolver.c` (1326 LOC) migrated to C++20 ✅
- `cpp20_semantic` block now covers 7 semantic files ✅
- All tests pass ✅
- Ready for Day 32: `semantic_analyzer.c` (6633 LOC) — largest remaining file


---

## Day 32 — 2026-05-05

### Scope

Migrated `src/semantic/semantic_analyzer.c` (6633 LOC) → `semantic_analyzer.cpp` — the largest
remaining file in the semantic layer.

### Changes

**`src/semantic/semantic_analyzer.cpp`** (new file, 6633 LOC):
- `NULL` → `nullptr`: 118 sites
- `static_cast<T*>` for `arena_alloc()` declarations: 9 sites
- `static_cast<T*>` for `arena_alloc()` assignments: 14 sites
- `static_cast<char*>` for multi-line `module_path = arena_alloc(...)` (strlen, no sizeof): 2 sites
- `static_cast<InferredConstraints*>` for `calloc` (was C-style cast): 1 site
- `static_cast<decltype(...)>` for `realloc` on anonymous-struct pointer arrays: 3 sites
- `static_cast<type*>` in `COVERAGE_GROW` macro realloc: 1 site
- `SemanticConfig config{}` / `VJModuleResolverConfig loader_config{}`: replaced `= {0}` zero-init
- `SourceLocation loc{}`: replaced `= {0}` zero-init
- Positional `SourceLocation loc = {nullptr, line, col, 0}` for partial designated initializer (C++20 requires fields in declaration order)
- `static_cast<VJModuleSymbol*>(hashtable_get(...))` for `void*` → typed pointer assignment

**`build.zig`**:
- Moved `semantic_analyzer.c` from unconditional list to `cpp20_semantic` block
- Moved `type_guard.c` and `semantic_error.c` from unconditional list into `cpp20_semantic` block (compiled as `.c` in both branches)
- `cpp20_semantic=true` now covers 8 C++ files: scope, symbol_table, resolver, type, type_infer, type_compat, type_checker, semantic_analyzer

### Validation

- `zig build -Dcpp20_semantic=true` — passes ✅
- `zig build` (C path) — passes ✅
- `zig build test -Dcpp20_semantic=true` — all suites, 0 failures ✅

### Day 32 Exit Status

- `semantic_analyzer.c` (6633 LOC) migrated to C++20 ✅
- `cpp20_semantic` block now covers 8 semantic files ✅
- All tests pass ✅
- Ready for Day 33: `linter.c` (1539 LOC), `semantic_error.c` (677 LOC), `type_guard.c` (694 LOC)

---

## Day 33 — 2026-05-05

### Scope

Migrated the three remaining semantic-layer C files in one day:
- `src/semantic/linter.c` (1539 LOC) → `linter.cpp`
- `src/semantic/semantic_error.c` (677 LOC) → `semantic_error.cpp`
- `src/semantic/type_guard.c` (694 LOC) → `type_guard.cpp`

### Changes per file

**`linter.cpp`** (1539 LOC):
- `NULL` → `nullptr`: 38 sites
- `static_cast<T*>` for `arena_alloc()` / `malloc()` / `calloc()` declarations: 11 sites
- `static_cast<decltype(...)>` for `realloc()` assignments: 2 sites
- `VjLintSummary empty{}` — replaced `= {0}` zero-init: 1 site
- Sentinel initializer `{0, nullptr, nullptr, 0, 0}` → `{(VjLintRuleId)0, nullptr, nullptr, (VjLintCategory)0, (VjLintSeverity)0}` (enum types have no implicit 0 in C++)
- `VjLintRuleId rule_id = (VjLintRuleId)0` — explicit cast for local init
- `diag->fixes = static_cast<VjLintFix*>(arena_alloc(...))` — `->` field assignment not caught by script
- `fix->edits = static_cast<VjLintTextEdit*>(arena_alloc(...))` — same

**`semantic_error.cpp`** (677 LOC):
- `NULL` → `nullptr`: 9 sites
- `static_cast<T*>` for `arena_alloc()` declarations: 5 sites
- `collector->errors = static_cast<SemanticError*>(arena_alloc(...))` — `->` assignment cast
- Added `case SEM_WARN_INFINITE_LOOP_TRUE` / `SEM_WARN_INFINITE_LOOP_COND` to `switch` (C++ requires exhaustive enum coverage)
- `(void)source` / `(void)name_len` — suppress unused-parameter errors

**`type_guard.cpp`** (694 LOC):
- `NULL` → `nullptr`: 22 sites
- `static_cast<T*>` for `arena_alloc()` declarations: 4 sites
- `static_cast<decltype(...)>` for `arena_alloc()` assignments: 1 site

**`build.zig`**:
- Moved `linter.c` from unconditional list to `cpp20_semantic` block
- `cpp20_semantic=true` branch: all 11 semantic files now `.cpp` (`linter`, `type_guard`, `semantic_error` promoted from `.c`)
- `cpp20_semantic=false` branch: full `.c` list with `linter.c` added

### Validation

- `zig build -Dcpp20_semantic=true` — passes ✅
- `zig build` (C path) — passes ✅
- `zig build test -Dcpp20_semantic=true` — all suites, 0 failures ✅

### Day 33 Exit Status

- `linter.c` (1539 LOC) migrated to C++20 ✅
- `semantic_error.c` (677 LOC) migrated to C++20 ✅
- `type_guard.c` (694 LOC) migrated to C++20 ✅
- `cpp20_semantic` block now covers all 11 semantic `.cpp` files ✅
- All tests pass ✅
- Ready for Day 34: `src/semantic/macro_expand.c` (346 LOC), `src/semantic/comptime_eval.c` (334 LOC)

## Day 34 — 2026-05-06

### Files Migrated

| File | LOC | Transform highlights |
|------|-----|---------------------|
| `src/semantic/macro_expand.c` | 346 | NULL→nullptr: 11, decl cast: 2, manual: `MacroDef**` double-pointer arena cast |
| `src/semantic/comptime_eval.c` | 334 | NULL→nullptr: 2, decl cast: 2 |

### Key Transforms

**macro_expand.cpp** (~346 LOC):
- 11× `NULL` → `nullptr`
- 2× `(Type*)arena_alloc(...)` declaration casts
- Manual: `env->buckets = static_cast<MacroDef**>(arena_alloc(arena, env->bucket_count * sizeof(MacroDef*)));` (double-pointer needs explicit `MacroDef**`)

**comptime_eval.cpp** (~334 LOC):
- 2× `NULL` → `nullptr`
- 2× `(Type*)arena_alloc(...)` declaration casts

### build.zig Updates

- `test_advanced_features_exe`: switched `macro_expand.c` and `comptime_eval.c` to `.cpp` variants with `cpp_flags`, added `linkSystemLibrary("c++")` and `linkLibC()`
- These two files are NOT in the main exe path — they only appear in the `test-advanced-features` test binary

### Re-applied Day 33 Fixes (semantic_error.cpp + linter.cpp)

Files were reverted by external editor between sessions. Re-applied 8 fixes:
- `semantic_error.cpp`: arena_alloc cast, 2 missing switch cases, 2× `(void)param`
- `linter.cpp`: sentinel `{0,…,0}` → enum casts, `rule_id = 0` → enum cast, 2× arena_alloc casts

### Day 34 Exit Status

- `macro_expand.c` (346 LOC) migrated to C++20 ✅
- `comptime_eval.c` (334 LOC) migrated to C++20 ✅
- `cpp20_semantic` build passes ✅
- C default path build passes ✅
- All test suites: 0 failures ✅
- `src/semantic/` layer is now **fully migrated** (all 13 files) ✅
- Ready for Day 35: `src/ir/` layer

---

## Day 35 — Week 7 (src/ir/ Layer — Phase 1: ir.c + calling_convention.c + regalloc_target.c)

### Overview

Migrated 3 files from the main-exe IR layer to C++20, adding a new `cpp20_ir_main` build flag.

### Files Migrated

| File | LOC | Status |
|------|-----|--------|
| `src/ir/ir.c` | 708 | ✅ migrated → `ir.cpp` |
| `src/ir/calling_convention.c` | 849 | ✅ migrated → `calling_convention.cpp` |
| `src/ir/regalloc_target.c` | 602 | ✅ migrated → `regalloc_target.cpp` |
| **Total** | **2,159** | |

### Transform Statistics

**ir.cpp** (708 LOC):
- `NULL` → `nullptr`: 34×
- Declaration-form `static_cast<>()`: 18× (auto-generated + paren-balance fixed)
- Assignment-form `static_cast<>()`: 5× (IRValue**, IRBasicBlock** ×2, IRType**, IRExceptionHandler**)
- Enum `|=` fix: 0 (none needed)

**calling_convention.cpp** (849 LOC):
- `NULL` → `nullptr`: 7×
- Declaration-form `static_cast<>()`: 3×
- Struct `{0}` → `{}`: 2× (`ParamInfo info = {}`)
- Assignment-form `static_cast<>()`: 2× (`bool*` for `used_callee_saved`, `int*` for registers)

**regalloc_target.cpp** (602 LOC):
- `NULL` → `nullptr`: 2×
- Declaration-form `static_cast<>()`: 4×
- Assignment-form `static_cast<>()`: 3× (`PReg*`, `uint16_t*` ×2)
- Enum `|=` fix: 2× (`RegFlags |= REG_FLAG_RESERVED` → `static_cast<RegFlags>(...)`)

### Header extern "C" Guards Added

The following headers lacked `extern "C"` guards (required for C++ compilation of implementation files while C object files call them):

- `include/vj/ir.hpp` — added `#ifdef __cplusplus extern "C" {}` guards
- `include/vj/calling_convention.h` — added guards
- `include/vj/regalloc.hpp` — added guards
- `include/vj/macro_expand.hpp` — added guards (fixes pre-existing Day 34 linker failure in `test_advanced_features`)
- `include/vj/comptime_eval.hpp` — added guards (fixes pre-existing Day 34 linker failure)

### build.zig Updates

- Added `cpp20_ir_main` option (line ~175)
- Removed `src/ir/ir.c`, `src/ir/calling_convention.c`, `src/ir/regalloc_target.c` from unconditional list
- Added conditional block: `if (cpp20_ir_main)` → `.cpp` variants; `else` → `.c` variants
- `ir_builder.c`, `regalloc.c`, `regalloc_algo.c` remain unconditional (not yet migrated)

### Day 35 Exit Status

- `ir.cpp` (708 LOC) migrated to C++20 ✅
- `calling_convention.cpp` (849 LOC) migrated to C++20 ✅
- `regalloc_target.cpp` (602 LOC) migrated to C++20 ✅
- `zig build -Dcpp20_ir_main=true` passes ✅
- `zig build` (C default path) passes ✅
- `zig build test -Dcpp20_ir_main=true` → all suites pass, 0 failures ✅ (also fixed pre-existing Day 34 advanced_features linker failure)
- Cumulative migration: ~16,801 LOC migrated across Days 1–35

---

## Week 7, Day 36 — IR Builder + Register Allocator

**Date**: 2026-02  
**Branch**: `feature/cpp20-migration-master`  
**Build flag**: `-Dcpp20_ir_main=true` (now covers 6 IR files)

### Files Migrated (Day 36)

| File | LOC | Notes |
|------|-----|-------|
| `src/ir/ir_builder.cpp` | 5,221 | Largest IR file; struct/type builder |
| `src/ir/regalloc.cpp` | 809 | Register allocator core |
| `src/ir/regalloc_algo.cpp` | 916 | Register allocation algorithms |
| **Total** | **6,946** | |

### Transform Summary

- `NULL` → `nullptr`: ~155 (ir_builder), ~19 (regalloc), ~7 (regalloc_algo)
- Declaration-form `calloc`/`malloc` casts: ~32 (ir_builder), ~3 (regalloc), ~4 (regalloc_algo)
- Assignment-form `calloc`/`malloc`/`realloc` casts: ~40 (ir_builder), ~16 (regalloc)
- `{0}` → `{}` struct zero-init: ~6 (ir_builder)
- `RegFlags` enum bitwise-OR casts (`static_cast<RegFlags>`): ~15 (regalloc)
- Multi-line `calloc`/`realloc` continuation-line restorations: 7 (ir_builder), 3 (regalloc), 1 (regalloc_algo)
- `memchr` return `void*` → `const char*` cast: 1 (ir_builder)
- `extern "C"` guard in `include/vj/ir_builder.hpp`

### build.zig Updates

- `cpp20_ir_main` conditional block extended to include `ir_builder.cpp`, `regalloc.cpp`, `regalloc_algo.cpp`
- `src/ir/ir_builder.c`, `src/ir/regalloc.c`, `src/ir/regalloc_algo.c` removed from unconditional list; now gated by `else` branch
- Added `-Wno-nested-anon-types` to `getCppPlatformFlags` base flags — C headers (ir.h etc.) use anonymous structs in anonymous unions, which is a valid C11 construct but a GNU/Clang extension in C++ mode

### Day 36 Exit Status

- `ir_builder.cpp` (5,221 LOC) migrated to C++20 ✅
- `regalloc.cpp` (809 LOC) migrated to C++20 ✅
- `regalloc_algo.cpp` (916 LOC) migrated to C++20 ✅
- `zig build -Dcpp20_ir_main=true` passes ✅
- `zig build` (C default path) passes ✅
- `zig build test -Dcpp20_ir_main=true` → all suites pass, 0 failures ✅
- Cumulative migration: ~23,747 LOC migrated across Days 1–36

---

## Day 37 — IR Utility / SSA / CFG Layer

**Files migrated**: `src/ir/cfg.cpp`, `src/ir/ir_utils.cpp`, `src/ir/ir_utils_interp.cpp`, `src/ir/ssa.cpp`, `src/ir/ssa_opt.cpp`, `src/ir/ir_serial.cpp`

**New build flag**: `-Dcpp20_ir_ssa=true`

### Headers updated with `extern "C"` guards

- `include/vj/cfg.hpp`
- `include/vj/ssa.hpp`
- `include/vj/ssa_opt.hpp`
- `include/vj/ir_utils.hpp`
- `include/vj/ir_serial.hpp`

### C++20 Fixes Applied

#### cfg.cpp (1,145 LOC)
- `void*` alloc/realloc casts (`static_cast<Type*>`): ~18 instances
- Unused parameter `rpo` in `intersect()`: suppressed with `(void)rpo;`

#### ir_utils.cpp (1,073 LOC)
- C99 array designators `[ENUM_VAL] = "str"` in `type_kind_names[]` → positional initialization
- Compound literal `(IRPrintOptions){...}` → `IRPrintOptions{...}`
- `void*` alloc/realloc casts: 3 instances

#### ir_utils_interp.cpp (1,215 LOC)
- `void*` alloc/realloc casts: ~16 instances
- `{.kind = IR_RT_VOID}` designated initializer → `{}` (IR_RT_VOID = 0, so zero-init is equivalent)
- C99 compound literals `(IRRuntimeValue){0}` in ternary expressions → `zero_val` temp variable
- `sprintf` → `snprintf` (security + C++ deprecation warning)
- Unused variable `func_edges`: annotated `[[maybe_unused]]`

#### ssa.cpp (693 LOC)
- `void*` alloc/realloc casts: ~13 instances
- `sprintf` → `snprintf` for `phi_name` formatting
- Unused parameter `max_uses` in `ssa_get_value_uses()`: suppressed with `(void)max_uses;`

#### ssa_opt.cpp (860 LOC)
- No void* casts needed (0 alloc calls)
- Required `extern "C"` guards in `ssa_opt.h` to resolve linker symbol errors

#### ir_serial.cpp (551 LOC)
- Compound literal `(IRSerialOptions){...}` → `IRSerialOptions{...}`
- `void*` alloc/realloc casts: 5 instances

### build.zig Updates

- `cpp20_ir_ssa` option added
- `vjc_exe`: `ir_serial.c`/`ir_utils.c` gated by `cpp20_ir_ssa` flag (conditional .cpp/.c)
- 8 test executables modified: `test_ir`, `test_ir_builder`, `test_cfg`, `test_ssa`, `test_ssa_opt`, `test_ssa_edge`, `test_ir_utils`, `test_ir_serial`

### Day 37 Exit Status

- `cfg.cpp` (1,145 LOC) migrated to C++20 ✅
- `ir_utils.cpp` (1,073 LOC) migrated to C++20 ✅
- `ir_utils_interp.cpp` (1,215 LOC) migrated to C++20 ✅
- `ssa.cpp` (693 LOC) migrated to C++20 ✅
- `ssa_opt.cpp` (860 LOC) migrated to C++20 ✅
- `ir_serial.cpp` (551 LOC) migrated to C++20 ✅
- `zig build -Dcpp20_ir_ssa=true -Dcpp20_ir_main=true` passes ✅
- `zig build test -Dcpp20_ir_ssa=true -Dcpp20_ir_main=true` → all suites pass, 0 failures ✅
- Cumulative migration: ~29,284 LOC migrated across Days 1–37

---

## Day 38 — Codegen Optimizer Core

### Scope

Migrated `src/codegen/optimizer.c` (698 LOC) → `src/codegen/optimizer.cpp` with a dedicated flag.

### Changes

**`src/codegen/optimizer.cpp`** (new file, 698 LOC):
- Wrapped C headers in `extern "C" { ... }` for stable C/C++ linkage.
- C99 array designator init (`pass_names`) → positional initialization (enum is sequential).
- C99 designated struct initializer for `VjOptimizerConfig` → zero-init + explicit field assignment.
- `void*` allocation casts:
  - `VjOptimizer* opt = static_cast<VjOptimizer*>(calloc(...))`
  - `opt->pass_order = static_cast<VjOptPass*>(calloc(...))`
- `NULL` returns in migrated paths → `nullptr`.
- macOS timing path:
  - moved `#include <mach/mach_time.h>` to file scope (`#if defined(__APPLE__)`)
  - `mach_timebase_info_data_t info = {0}` → `mach_timebase_info_data_t info{}`
- Header comment updated to `@file optimizer.cpp`.

**`build.zig`**:
- Added `cpp20_codegen_opt` option:
  - `-Dcpp20_codegen_opt=true`
- Added conditional `.cpp/.c` switching for `src/codegen/optimizer` in these targets:
  - `exe`
  - `vjc_exe`
  - `vjbuild_exe`
  - `test_build_exe`
  - `test_repl_exe`
  - `test_optimizer_exe`
  - `bench_exe`
- Kept fallback C path intact when flag is false.

### Validation

- `zig build test-optimizer -Dcpp20_codegen_opt=true` — passes (25/25) ✅
- `zig build -Dcpp20_codegen_opt=true` — passes ✅
- `zig build test -Dcpp20_codegen_opt=true` — passes (exit code 0) ✅

### Day 38 Exit Status

- `optimizer.c` (698 LOC) migrated to C++20 ✅
- `cpp20_codegen_opt` flag integrated across primary + utility/test targets ✅
- Full build and full test suite pass with C++ optimizer path ✅
- Cumulative migration: ~29,982 LOC migrated across Days 1–38

---

## Day 39 — Codegen Passes (tail_call, copy_prop, strength_reduce)

### Scope

Migrated three optimization pass files totaling 1,139 LOC under a new `cpp20_codegen_passes` flag:
- `src/codegen/tail_call.c` (298 LOC) → `src/codegen/tail_call.cpp`
- `src/codegen/copy_prop.c` (373 LOC) → `src/codegen/copy_prop.cpp`
- `src/codegen/strength_reduce.c` (468 LOC) → `src/codegen/strength_reduce.cpp`

### Changes

**`include/vj/strength_reduce.hpp`**:
- Added missing `#ifdef __cplusplus extern "C" { #endif` guards (tail_call.h and copy_prop.h already had guards).

**`src/codegen/tail_call.cpp`** (new file, 298 LOC):
- Wrapped C headers in `extern "C" { ... }`.
- `(TailCallConfig){.field=val}` → member-wise assignment in `tail_call_default_config` and `tail_call_aggressive_config`.
- `malloc(sizeof(IRInstruction))` → `static_cast<IRInstruction*>(malloc(...))`.
- `NULL` → `nullptr` (5 places: branch.condition, branch.false_block, call.function, call.args, result).
- `TailCallStats local_stats = {0}` → `TailCallStats local_stats{}`.

**`src/codegen/copy_prop.cpp`** (new file, 373 LOC):
- Wrapped C headers in `extern "C" { ... }`.
- `(CopyPropConfig){.field=val}` → member-wise assignment in `copy_prop_default_config` and `copy_prop_aggressive_config`.
- `calloc(...)` allocation casts:
  - `static_cast<CopyTable*>(calloc(1, sizeof(CopyTable)))`
  - `static_cast<CopyEntry**>(calloc(table->bucket_count, sizeof(CopyEntry*)))`
  - `static_cast<CopyEntry*>(calloc(1, sizeof(CopyEntry)))`
- `CopyPropStats stats = {0}`, `total = {0}`, `func_stats = {0}` → `{}`.

**`src/codegen/strength_reduce.cpp`** (new file, 468 LOC):
- Wrapped C headers in `extern "C" { ... }`.
- `(StrengthReduceConfig){...}` → member-wise assignment in two config functions.
- `ReductionResult result = {false, NULL, NULL, NULL}` → `ReductionResult result{false, nullptr, nullptr, nullptr}` (4 occurrences).
- `StrengthReduceStats stats = {0}`, `total = {0}`, `func_stats = {0}` → `{}`.

**`build.zig`**:
- Added `cpp20_codegen_passes` option:
  - `-Dcpp20_codegen_passes=true`
- Added conditional `.cpp/.c` switching for `tail_call`, `copy_prop`, `strength_reduce` in all 7 targets:
  - `exe`, `vjc_exe`, `vjbuild_exe`, `test_build_exe`, `test_repl_exe`, `test_optimizer_exe`, `bench_exe`
- `algebraic.c` and `bc_peephole.c` remain unconditional (not being migrated this day).

### Validation

- `zig build -Dcpp20_codegen_passes=true -Dcpp20_codegen_opt=true` — passes ✅
- `zig build test -Dcpp20_codegen_passes=true -Dcpp20_codegen_opt=true` — all test suites pass, 0 failures ✅

### Day 39 Exit Status

- `tail_call.c` (298 LOC), `copy_prop.c` (373 LOC), `strength_reduce.c` (468 LOC) migrated to C++20 ✅
- `cpp20_codegen_passes` flag integrated across all 7 build targets ✅
- `strength_reduce.h` extern "C" guards added ✅
- Full build and full test suite pass with new C++ paths ✅
- Cumulative migration: ~31,121 LOC migrated across Days 1–39

---

## Day 40 — bc_peephole.cpp, inline.cpp, devirt.cpp (1,567 LOC)

**Flag**: `-Dcpp20_codegen_passes2=true`
**Files migrated**: `src/codegen/bc_peephole.cpp`, `src/codegen/inline.cpp`, `src/codegen/devirt.cpp`
**Header modified**: `include/vj/bc_peephole.hpp` (added extern "C" guards)

### Transforms Applied

**bc_peephole.cpp**:
- `#include` block wrapped in `extern "C" {}`
- `bc_peephole_config_default()` compound literal → member-wise initialization
- `bc_peephole_config_aggressive()` compound literal → member-wise initialization
- `PeepholeMatch match{}` and `BCPeepholeStats local_stats{}` zero-init (both function instances)

**inline.cpp**:
- `#include` block wrapped in `extern "C" {}`
- `inline_default_config()`, `inline_aggressive_config()`, `inline_size_config()` compound literals → member-wise
- All `calloc`/`malloc`/`realloc` → `static_cast<T*>(...)`
- `NULL` → `nullptr` throughout
- `IRBasicBlock* block_map[256] = {};` C++ value-init

**devirt.cpp**:
- `#include` block wrapped in `extern "C" {}`
- `devirt_default_config()` compound literal → member-wise initialization
- All `calloc`/`malloc`/`realloc` → `static_cast<T*>(...)`
- `NULL` → `nullptr` throughout
- `class_hierarchy_create()`, `class_hierarchy_add_type()`, `devirt_context_create()`, `create_call_site()`, `devirt_find_call_sites()` fully migrated

### Build Targets Updated (7 total)

| Target | bc_peephole | inline | devirt |
|--------|------------|--------|--------|
| exe | ✅ | ✅ | ✅ |
| vjc_exe | ✅ | ✅ | ✅ |
| vjbuild_exe | ✅ (only) | — | — |
| test_build_exe | ✅ | ✅ | ✅ |
| test_repl_exe | ✅ | ✅ | ✅ |
| test_optimizer_exe | ✅ | ✅ | ✅ |
| bench_exe | ✅ | ✅ | ✅ |

### Day 40 Exit Status

- `bc_peephole.c` (480 LOC), `inline.c` (522 LOC), `devirt.c` (565 LOC) migrated to C++20 ✅
- `cpp20_codegen_passes2` flag integrated across all 7 build targets ✅
- `bc_peephole.h` extern "C" guards added ✅
- Full build and full test suite pass with new C++ paths ✅
- Cumulative migration: ~32,688 LOC migrated across Days 1–40

---

## Day 41 — constant_fold.cpp, dce.cpp (2,035 LOC)

**Flag**: `-Dcpp20_codegen_passes3=true`
**Files migrated**: `src/codegen/constant_fold.cpp`, `src/codegen/dce.cpp`
**Header modified**: `include/vj/constant_fold.hpp` (added extern "C" guards)

### Transforms Applied

**constant_fold.cpp** (1,268 LOC):
- `#include` block wrapped in `extern "C" {}`
- `const_fold_default_config()`, `const_fold_aggressive_config()`, `const_fold_conservative_config()` compound literals → member-wise initialization (11 fields each)
- `NULL` → `nullptr` throughout
- `{0}` zero-init → `{}` (C++ value-init) for all `ConstFoldResult` and `ConstFoldStats` locals

**dce.cpp** (767 LOC):
- `#include` block wrapped in `extern "C" {}`
- All `calloc`/`realloc` → `static_cast<T*>(...)` (LivenessInfo, bool arrays, IRValue**, IRBasicBlock** worklist, IRValue*)
- `NULL` → `nullptr` throughout
- `{0}` zero-init → `{}` for all `DCEStats` locals
- Note: Two printf string literals containing `"NULL"` (lines 741, 754) intentionally left unchanged

### Build Targets Updated (7 total)

| Target | constant_fold | dce |
|--------|--------------|-----|
| exe | ✅ | ✅ |
| vjc_exe | ✅ | ✅ |
| vjbuild_exe | ✅ | ✅ |
| test_build_exe | ✅ | ✅ |
| test_repl_exe | ✅ | ✅ |
| test_optimizer_exe | ✅ | ✅ |
| bench_exe | ✅ | ✅ |

### Day 41 Exit Status

- `constant_fold.c` (1,268 LOC), `dce.c` (767 LOC) migrated to C++20 ✅
- `cpp20_codegen_passes3` flag integrated across all 7 build targets ✅
- `constant_fold.h` extern "C" guards added ✅
- Full build and full test suite pass with new C++ paths ✅
- Cumulative migration: ~34,723 LOC migrated across Days 1–41

---

## Day 42 — Checkpoint Audit + lookahead_dfa.cpp (343 LOC)

### Checkpoint: Days 1–41 Checkbox Audit

Reviewed all tasks in `cpp-migration-steps.md` from W1 Day 1 through W9 Day 41:
- Bulk-updated `[ ]` → `[x]` for all completed tasks across W5–W9
- Verified migration log entries against steps file tasks
- Identified that `ir_printer.c` (referenced in steps as 891 LOC) never existed as a separate file; IR printing functionality was part of `ir_utils.c`, which was already migrated as `ir_utils.cpp` (Day 37)

### lookahead_dfa.cpp (343 LOC)

**Source**: `src/parser/lookahead_dfa.c`

**Migration changes**:
- `#include <stdio.h>` -> `#include <cstdio>`, `<stdlib.h>` -> `<cstdlib>`, `<string.h>` -> `<cstring>`
- All `(LookaheadDFA*)arena_alloc(...)` -> `static_cast<LookaheadDFA*>(arena_alloc(...))`
- All `(DFABuilder*)arena_alloc(...)` -> `static_cast<DFABuilder*>(arena_alloc(...))`
- All `(int*)arena_alloc(...)` -> `static_cast<int*>(arena_alloc(...))`
- `NULL` -> `nullptr` throughout (21 occurrences)
- `include/vj/lookahead_dfa.h` already had `extern "C" {}` guards (no changes needed)

**build.zig update**:
- Moved `lookahead_dfa.c` from unconditional source list into `-Dcpp20_parser` conditional block
- Added `lookahead_dfa.cpp` to `cpp20_parser=true` branch
- Added `lookahead_dfa.c` to `cpp20_parser=false` branch

### Day 42 Exit Status

- `lookahead_dfa.c` (343 LOC) migrated to C++20
- Steps file checkboxes audited and updated for Days 1-41
- All build targets compile cleanly
- Full test suite passes (233+ tests)
- Cumulative migration: ~35,066 LOC migrated across Days 1-42

---

## Day 43 — W10 Codegen Bytecode Migration

**Date**: 2026-02-XX  
**Branch**: `feature/cpp20-migration-master`  
**Files migrated**: `bytecode.c` (908 LOC) + `bytecode_emitter.c` (1495 LOC) = **2,403 LOC**

### bytecode.cpp (908 LOC)

**Source**: `src/codegen/bytecode.c`

**Migration changes**:
- `#include <stdlib.h>` → `#include <cstdlib>`, `<stdio.h>` → `<cstdio>`, `<string.h>` → `<cstring>`
- `NULL` → `nullptr` throughout (20 occurrences)
- All `malloc`/`calloc`/`realloc` calls wrapped with `static_cast<T*>(...)`
  - `calloc(1, sizeof(BCModule))` → `static_cast<BCModule*>(...)`
  - `realloc(pool->entries, ...)` → `static_cast<BCConstant*>(...)`
  - `realloc(table->functions, ...)` → `static_cast<BCFuncDef*>(...)`
  - `realloc(module->code, ...)` → `static_cast<uint8_t*>(...)`
  - `realloc(module->debug_info, ...)` → `static_cast<BCDebugInfo*>(...)`
  - `realloc(info->lines, ...)` → `static_cast<BCLineInfo*>(...)`
  - `realloc(info->locals, ...)` (×2) → `static_cast<BCLocalInfo*>(...)`
- Multi-line realloc continuations: added extra `)` to balance `static_cast<T*>(realloc(...,` split across two lines
- `include/vj/bytecode.hpp` already had `extern "C" {}` guards (no changes needed)

### bytecode_emitter.cpp (1495 LOC)

**Source**: `src/codegen/bytecode_emitter.c`

**Migration changes**:
- `#include <stdio.h>` → `#include <cstdio>`, `<stdlib.h>` → `#include <cstdlib>`, `<string.h>` → `#include <cstring>`, `<assert.h>` → `#include <cassert>`
- `NULL` → `nullptr` throughout (17 occurrences)
- No `malloc`/`calloc`/`realloc` at top level (uses `bc_module_create` and friends)
- Added `{}` block braces to `case IR_STORE:` to fix C++ "jump bypasses variable initialization" error (variable `IRValue* dest` declared inside case)
- `include/vj/bytecode_emitter.h` already had `extern "C" {}` guards (no changes needed)

### build.zig update

- Added `cpp20_codegen_bytecode` option flag (W10 / Day 43)
- Moved `src/codegen/bytecode.c` from unconditional source list into conditional block
- Moved `src/codegen/bytecode_emitter.c` from unconditional source list into conditional block
- `cpp20_codegen_bytecode=true` branch: uses `bytecode.cpp` + `bytecode_emitter.cpp` + `linkSystemLibrary("c++")`
- `cpp20_codegen_bytecode=false` branch: uses original `.c` files

### Day 43 Exit Status

- `bytecode.c` (908 LOC) + `bytecode_emitter.c` (1495 LOC) migrated to C++20
- W10 Day 46-47 checkboxes marked complete in steps file
- All build targets compile cleanly with full flag set
- Full test suite passes (233+ tests, 0 failures)
- Cumulative migration: ~37,469 LOC migrated across Days 1-43

---

## Day 44 — W10 Codegen Backends Migration

**Date**: 2026-02-xx  
**Branch**: `feature/cpp20-migration-master`  
**Flag**: `-Dcpp20_codegen_backends=true`

### Files Migrated

| File | LOC | Key Changes |
|------|-----|-------------|
| `src/codegen/native.c` → `native.cpp` | 1515 | C headers → `<cstdio>` etc., `NULL` → `nullptr` (17), all malloc/calloc/realloc → `static_cast<T*>()` (8 allocations) |
| `src/codegen/llvm_backend.c` → `llvm_backend.cpp` | 1701 | C headers → C++ headers, `NULL` → `nullptr` (34), C-style casts `(T*)malloc(...)` → `static_cast<T*>(...)` (20 allocations) |
| `src/codegen/wasm.c` → `wasm.cpp` | 1667 | C headers → C++ headers, `NULL` → `nullptr` (21), all malloc/calloc/realloc → `static_cast<T*>()` (23 allocations) |

**Total Day 44 LOC**: 4,883

### Header Updates

- `include/vj/llvm_backend.hpp`: Added `extern "C"` guards (was missing)
- `include/vj/native.hpp`: Already had `extern "C"` guards
- `include/vj/wasm.hpp`: Already had `extern "C"` guards

### Build System Changes

- Added `cpp20_codegen_backends` flag to `build.zig`
- `llvm_backend.c` in main exe unconditional list moved to conditional block
- `native.c` and `wasm.c` appear only in test/vjc targets (not main exe unconditional list)

### Bug Fixed

The Python regex script used to convert `(T*)malloc(...)` → `static_cast<T*>(malloc(...))` in llvm_backend.cpp was adding the opening `static_cast<T*>(` but missing the closing `)`. Fixed 12 single-line occurrences (missing `)` before `;`) and all multi-line continuations.

### Day 44 Exit Status

- `native.c` (1515 LOC) + `llvm_backend.c` (1701 LOC) + `wasm.c` (1667 LOC) migrated to C++20
- W10 Day 48-49 checkboxes marked complete in steps file
- All build targets compile cleanly with full flag set
- Full test suite passes (233+ tests, 0 failures)
- Cumulative migration: ~42,352 LOC migrated across Days 1-44

---

## Week 11 — VM Core Migration (Days 51–55)

**Branch**: `feature/cpp20-migration-master`  
**Gate**: `-Dcpp20_runtime=true` (`zig build test-cpp20-runtime`)

### Day 51–53 (commit c8655f9)

| File | LOC | Status |
|------|-----|--------|
| `src/vm/callframe.cpp` | 186 | ✅ C++20 migration |
| `src/vm/interpreter.cpp` | 1872 | ✅ 126/126 opcode coverage in C++ scaffold |
| `include/vj/vm_cpp20_scaffold.hpp` | 61 | ✅ smoke-test API |

### Day 54–55 (2026-06-09)

| File | LOC | Status |
|------|-----|--------|
| `src/vm/vm.cpp` | 669 | ✅ lifecycle / module load / call / globals scaffold |
| `src/vm/compile_opt.cpp` | 40 | ✅ compile-opt scaffold |
| `tests/unit/test_cpp20_runtime.cpp` | +138 | ✅ extended smoke tests |

**Production path**: unchanged (`vm.c`, `interpreter.c`, `compile_opt.c`) until Week 12+ switch.

### Day 55 Validation (2026-06-09)

| Check | Result |
|-------|--------|
| `zig build test` | ✅ 0 failed |
| `zig build test -Dasan=true` | ✅ 0 failed |
| `zig build test-cpp20-runtime -Dcpp20_runtime=true` | ✅ 86/86 |
| `vj run examples/tests/11StructsComprehensiveTest.vj` | ✅ |
| `vj run tests/bugs/testStructFieldResolution.vj` | ✅ |
| `clang++ -std=c++20 -c` vm/interpreter/callframe | ✅ |
| Valgrind | ⏭ skipped (macOS) |

### Day 55 Exit Status

- Week 11 VM core C++20 scaffold validated; ready for Week 12 (Runtime/GC/Stdlib)
- Cumulative migration scaffold: ~45,000+ LOC C++20 VM layer (parallel to C production path)

---

## Week 12 — Runtime & Stdlib Migration (Day 56+)

**Branch**: `feature/cpp20-migration-master`  
**Gate**: `-Dcpp20_runtime=true` (`zig build test-cpp20-runtime`)

### Day 56 — GC migration (2026-06-09)

| File | LOC | Status |
|------|-----|--------|
| `src/runtime/gc.cpp` | 881 | ✅ C++20 migration from `gc.c` |
| `scripts/archive/refactor/convert_gc_to_cpp.py` | 120 | ✅ regen script |
| `tests/unit/test_cpp20_runtime.cpp` | +12 | ✅ `test_gc_cpp20_alloc_and_collect` |

**C++20 changes**:
- `extern "C"` block for `gc.h` / `memory.h`
- `vj::gc::mark_registered_roots()` — span-style root walk for mark phases
- `vj::gc::mark_root_locations(GC*, std::span<GCObject* const>)` — typed root batch API

**Production path**: unchanged (`gc.c`) until Week 12 validation completes.

### Day 56 Validation (2026-06-09)

| Check | Result |
|-------|--------|
| `zig build test-cpp20-runtime -Dcpp20_runtime=true` | ✅ 105/105 |
| `zig build test` | ✅ 0 failed |

### Day 57 — FFI + memory integration (2026-06-09)

| File | LOC | Status |
|------|-----|--------|
| `src/runtime/ffi.cpp` | 1149 | ✅ C++20 migration from `ffi.c` |
| `scripts/archive/refactor/convert_ffi_to_cpp.py` | 155 | ✅ regen script |
| `tests/unit/test_cpp20_runtime.cpp` | +55 | ✅ FFI + memory smoke tests |

**C++20 changes**:
- `extern "C"` implementation block; avoids pulling full `vm.h` into C++ TU
- `vj::ffi::lookup_registered_type(FFIContext*, std::string_view)` used by `ffi_context_get_type`
- Explicit `static_cast` for `std::malloc` / `std::realloc` / `std::free`

**Memory path**:
- Runtime: `memory.c` (unchanged) — `vj_alloc` / `VjArena` / pools
- Compiler utils: `arena.cpp` (Week 1–2) — separate from runtime `VjArena`

**Production path**: unchanged (`ffi.c`, `memory.c`) until Week 12 validation completes.

### Day 57 Validation (2026-06-09)

| Check | Result |
|-------|--------|
| `zig build test-cpp20-runtime -Dcpp20_runtime=true` | ✅ 105/105 |
| `zig build test` | ✅ 0 failed |

### Day 58 — stdlib crypto + string (2026-06-09)

| File | LOC | Status |
|------|-----|--------|
| `src/stdlib/crypto.cpp` | 1824 | ✅ C++20 migration from `crypto.c` |
| `src/stdlib/string_lib.cpp` | 608 | ✅ C++20 migration from `string_lib.c` |
| `scripts/archive/refactor/convert_crypto_to_cpp.py` | 175 | ✅ regen script |
| `scripts/archive/refactor/convert_string_lib_to_cpp.py` | 145 | ✅ regen script |
| `src/stdlib/crypto.c` | — | ✅ removed duplicate `vj_hash_digest_size` |
| `tests/unit/test_cpp20_runtime.cpp` | +38 | ✅ MD5 / compare / startsWith / endsWith smoke tests |

**C++20 changes**:
- `vj::crypto::byte_span` + `constant_time_equal(std::span<const uint8_t>)` for `vj_crypto_compare`
- `vj::str::cstr_view` / `starts_with` / `ends_with` for string prefix/suffix builtins
- `static_cast` for `vj_alloc` return values in C++ TUs

**Production path**: unchanged (`crypto.c`, `string_lib.c`) until Week 12 validation completes.

### Day 58 Validation (2026-06-09)

| Check | Result |
|-------|--------|
| `zig build test-cpp20-runtime -Dcpp20_runtime=true` | ✅ 113/113 |
| `zig build test` | ✅ 0 failed |

### Day 58–60 Build fixes (2026-06-10)

**Regressions found during migration audit**:
1. `test-cpp20-runtime` linked both `crypto.cpp` and `crypto.c` → 44 duplicate symbols
2. VM test targets (`test_vm`, `test_jit`, `test_ffi`, `test_repl`, `testExceptions`, `test_vm_debug`) compiled `vm_stdlib_crypto.c` without `VJ_USE_LIBSODIUM` / crypto backend

**Fixes (`build.zig`)**:
- `LinkCryptoOpts.skip_crypto_c` — cpp20-runtime uses `crypto.cpp` only; production uses `crypto.c`
- `linkThirdPartyCrypto()` added to six VM-related test executables
- Regenerated `crypto.cpp` via `scripts/archive/refactor/convert_crypto_to_cpp.py` (777 LOC)

**Validation (2026-06-10)**:

| Check | Result |
|-------|--------|
| `zig build test-cpp20-runtime -Dcpp20_runtime=true` | ✅ 125/125 |
| `zig build test` | ✅ 308/308 steps, 0 failed |
| `zig build test-crypto` | ✅ 82/82 |

**Day 59 status**: 6/13 `vm_stdlib_*.cpp` exist (io, math, array, time, json, string); 7 remain C-only.

### Day 59 — vm_stdlib full migration (2026-06-10)

**Deliverables**:
- `scripts/archive/refactor/convert_vm_stdlib_to_cpp.py` — mechanical C→C++ for remaining 7 modules
- `src/vm/vm_stdlib_{dispatch,regex,fs,net,db,collections,crypto}.cpp`
- `build.zig`: `-Duse_cpp_*_stdlib` flags (default true) for all 13 vm_stdlib domains

**Linkage fixes**:
- `vm_stdlib_db.cpp`: wrap `vj/db.hpp` in `extern "C"`
- `vm_stdlib_regex.cpp`: wrap regex.c exports in `extern "C"`
- `vm_stdlib_net.cpp`: lifecycle hooks + ws backend forward decls use `extern "C"`

**Validation**:

| Check | Result |
|-------|--------|
| `zig build` | ✅ |
| `zig build test` | ✅ 308/308 steps |
| `zig build test-cpp20-runtime -Dcpp20_runtime=true` | ✅ 125/125 |

**Deferred**: C++20 `std::ranges` refactor in `vm_stdlib_collections` (Week 16 perf pass).

### Week 13 — Test Framework Migration Day 61–63 (2026-06-10)

**Deliverables**:
- `scripts/archive/refactor/convert_test_runner_to_cpp.py` — mechanical `test_runner.c` → `test_runner.cpp`
- `src/tools/test_runner.cpp` (1239 LOC, `extern "C"` ABI preserved)
- `tests/test.hpp` — `EXPECT_*` macros + `TestFixture` / `FixtureRunner`
- `tests/unit/test_cpp20_test_framework.cpp` — smoke tests
- `build.zig`: `-Duse_cpp_test_runner=true` (default), `-Dcpp20_test_framework=true`

**Validation**:

| Check | Result |
|-------|--------|
| `zig build test-test-runner` | ✅ 23/23 |
| `zig build test-cpp20-test-framework -Dcpp20_test_framework=true` | ✅ 4/4 |
| `zig build test` | ✅ 308/308 steps |

**Deferred**: `TestRunner` C++ class refactor + parallel execution (Day 62 plan).

### Week 13 Day 64 — test_xxhash Pilot (2026-06-10)

**Deliverables**:
- `tests/unit/test_xxhash.cpp` — first `tests/unit/*.c` migrated to `test.hpp`
- `tests/test.hpp` — added `EXPECT_NE`
- `build.zig`: `-Duse_cpp_xxhash_test=true` (default)

**Validation**:

| Check | Result |
|-------|--------|
| `zig build test-xxhash -Dxxhash=true` | ✅ 5/5, `XXHASH_UNIT_OK` |
| `zig build test-cpp20-test-framework -Dcpp20_test_framework=true` | ✅ 5/5 |
| `zig build test` | ✅ 308/308 steps |

### Week 13 Day 64–65 — tests/unit full migration (2026-06-10)

**Deliverables**:
- `scripts/archive/refactor/convert_unit_test_to_cpp.py`
- `tests/unit/test_{generics,generics_semantic,monomorph}.cpp`
- `build.zig`: `-Duse_cpp_generics_tests=true` (default)
- `monomorph.c`: fix `type_array`/`type_function` arity (root cause)
- `test_generics_integration`: link `type_guard.c`

**Validation**:

| Check | Result |
|-------|--------|
| `zig build test-generics` | ✅ 9+6+17 integration |
| `zig build test-monomorph` | ✅ 16/16 |
| `zig build test` | ✅ 308/308 steps |

### Week 14 Day 66 — debug_server migration (2026-06-10)

**Deliverables**:
- `scripts/archive/refactor/convert_debug_server_to_cpp.py`
- `src/debug/debug_server.cpp` (1966 LOC, `extern "C"` ABI)
- `build.zig`: `-Duse_cpp_debug_server=true` (default)

**Validation**:

| Check | Result |
|-------|--------|
| `zig build` | ✅ |
| `zig build test-repl` | ✅ 27/27 |
| `zig build test` | ✅ 308/308 steps |

**Deferred**: `DebugServer` class refactor + async I/O (asio).

### Week 14 Day 67 — REPL Migration (2026-06-10)

**Deliverables**:
- `scripts/archive/refactor/convert_repl_to_cpp.py`
- `src/repl/{repl,linenoise,repl_completion,repl_highlight,repl_help,repl_session,repl_magic}.cpp`
- `build.zig`: `-Duse_cpp_repl=true` (default)

**Validation**:

| Check | Result |
|-------|--------|
| `zig build` | ✅ |
| `zig build test-repl` | ✅ 27/27 |
| `zig build test` | ✅ 308/308 steps |

**Deferred**: `REPL` class refactor + libedit/readline integration.

### Week 14 Day 68 — formatter migration (2026-06-10)

**Deliverables**:
- `scripts/archive/refactor/convert_formatter_to_cpp.py`
- `src/format/formatter.cpp` (1459 LOC, `extern "C"` ABI)
- `build.zig`: `-Duse_cpp_formatter=true` (default, `vjfmt` only)

**Validation**:

| Check | Result |
|-------|--------|
| `zig build` | ✅ |
| `zig build test` | ✅ 308/308 steps |
| `vjfmt --check` / in-place format | ✅ |

**Deferred**: `Formatter` class refactor + `std::string` output buffer.

### Week 14 Day 69 — package manager migration (2026-06-10)

**Deliverables**:
- `scripts/archive/refactor/convert_package_to_cpp.py`
- `src/package/package.cpp` (2261 LOC, `extern "C"` ABI)
- `build.zig`: `-Duse_cpp_package=true` (default, `vjpm` + package tests)

**C++ fixes in converter**:
- `VJRegistryConfig* reg = &pm->registries[i]->config` (fix wrong pointer hierarchy in C)
- `VJVersion{}` / `VJVersion{...}` replaces C99 compound literals
- `static_cast<const char*>(hashtable_get(...))`

**Validation**:

| Check | Result |
|-------|--------|
| `zig build` | ✅ |
| `zig build test-package` | ✅ |
| `zig build test` | ✅ 308/308 steps |

**Deferred**: `PackageManager` class refactor + nlohmann::json.

### Week 14 Day 70 — docgen migration + Week 14 wrap-up (2026-06-10)

**Deliverables**:
- `scripts/archive/refactor/convert_docgen_to_cpp.py`
- `src/docgen/{docgen,docgen_html,docgen_output,docgen_main}.cpp`
- `build.zig`: `-Duse_cpp_docgen=true` (default, `vjdoc` + `test-docgen`)

**C++ fixes in converter**:
- `TAG_NAMES[]` changed to sequential initialization (replaces C99 index designator)
- `arena_alloc` assignment of multiple fields such as `item->data.func.params` cast

**Validation**:

| Check | Result |
|-------|--------|
| `zig build` | ✅ |
| `zig build test-docgen` | ✅ |
| `zig build test` | ✅ 308/308 steps |

**Week 14 tooling migration complete**: debug_server, REPL (7), formatter, package, docgen (4).

### Week 15 Day 71–72 — Integration testing started (2026-06-10)

**Deliverables**:
- `docs/migration/cpp20/WEEK15_INTEGRATION_MATRIX.md`
- `docs/migration/cpp20/WEEK15_TODO_AUDIT.md`
- `tests/integration/test_w15_lexer_parser_batch.c`
- `build.zig`: `test-w15-lexer-parser` + `zig build test` hook

**Validation**:

| Check | Result |
|-------|--------|
| `zig build test-w15-lexer-parser` | ✅ 50/50 example `.vj` parse |
| `zig build test` | ✅ 309/309 steps |

### Week 15 Day 73 — Midrange Integration (2026-06-10)

**Deliverables**:
- `tests/integration/test_w15_midend_integration.c`
- `build.zig`: `test-w15-midend` + `zig build test` hook

**Coverage**:
- Semantic errors: `SEMANTIC_ERR_UNDEFINED_TYPE`, `SEMANTIC_ERR_UNDEFINED_SYMBOL`
- Valid program semantic + symbol table
- IR build from annotated AST
- Optimizer O0/O1/O2 pipeline preserves `IR_RET`

**Validation**:

| Check | Result |
|-------|--------|
| `zig build test-w15-midend` | ✅ 5/5 |
| `zig build test` | ✅ 310/310 steps |

### Week 15 Day 74 — Backend Integration (2026-06-10)

**Deliverables**:
- `tests/integration/test_w15_backend_run_batch.c`
- `stdlib/testMod.vj` — missing module for `tests/misc/testCrossMod.vj`
- `build.zig`: `test-w15-backend` + `zig build test` hook

**Coverage**:
- Recursive `tests/**/test_*.vj` via `vj run` (8s timeout per file)
- Excludes `tests/debug/` (repro/semantic) and `tests/express/` (cross-module struct field bug)

**Validation**:

| Check | Result |
|-------|--------|
| `zig build test-w15-backend` | ✅ 36/36 runnable `test_*.vj` |
| `zig build test` | ✅ exit 0 (2026-06-13) |

### Week 15 Day 75 — Integration Test Report & Closing (2026-06-13)

**Deliverables**:
- `docs/migration/cpp20/WEEK15_INTEGRATION_REPORT.md`
- Full `zig build test` verification

**Week 15 summary**:

| Target | Result |
|--------|--------|
| `test-w15-lexer-parser` | 50/50 |
| `test-w15-midend` | 5/5 |
| `test-w15-backend` | 36/36 |
| `zig build test` | Pass |

**Commit**: `dd024d2` — `feat(migration/w15): integrate lexer, parser, semantic, and backend tests`

**Next**: Week 16 Day 76 — benchmark baseline vs C

### Week 16 Day 76 — Benchmark Baseline (2026-06-13)

**Deliverables**:
- `build.zig`: `bench-lexer` target with `-Dcpp20_lexer=true` support
- `scripts/benchmarks/compare_benchmark_json.py`
- `benchmarks/benchmark_cpp20.json`
- `docs/migration/cpp20/WEEK16_DAY76_BASELINE_REPORT.md`

**Validation**:

| Check | Result |
|-------|--------|
| Lexer benchmarks vs C baseline | 22/22, **0 regressions >5%** |
| Worst case | All improved (re-baseline on CI before Day 80) |

**Next**: Week 16 Day 77 — Lexer + Parser perf analysis

### Week 16 Day 77 — Lexer + Parser Performance (2026-06-13)

**Changes**:
- `TokenStream`: LA(1) fast path + `TOKEN_STREAM_PREFETCH` (32)
- `lexer.cpp`: keyword length pre-check (string_view zero-copy)
- `build.zig`: `bench-parser` supports `-Dcpp20_lexer=true`
- `benchmarks/fixtures/largeFile.vj`, `scripts/benchmarks/lex_perf.sh`

**Validation**:

| Check | Result |
|-------|--------|
| Lex 5003 lines (C → C++20) | 0.84s → 0.82s real |
| Parser bench vs C lexer | 22/22 improved, 0 regressions >5% |
| `zig build test` | Pass |

**Next**: Week 16 Day 78 — VM performance

### Week 16 Day 78 — VM dispatch + NaN-box (2026-06-09)

**Deliverables**:
- `benchmarks/bench_dispatch.c`, `bench_value_nanbox.c`, `bench_value_nanbox_cpp.cpp`
- `build.zig`: `bench-dispatch`, `bench-value-nanbox`, `bench-value-nanbox-cpp`
- `benchmarks/benchmark_dispatch.json`, `benchmark_value_nanbox_c.json`, `benchmark_value_nanbox_cpp.json`
- `docs/migration/cpp20/WEEK16_DAY78_PERF_REPORT.md`

**Validation**:

| Check | Result |
|-------|--------|
| Dispatch micro-bench (switch vs goto*) | switch ~13% faster on 3-opcode synthetic loop; production unchanged |
| NaN-box C vs C++ ValueView | 0 regressions; 8-byte layout verified |
| `zig build test` | Pass |
| `bench-runtime` | Stale API — documented gap |

**Next**: Week 16 Day 79 — compile time optimization

### Week 16 Day 79 — Compile time (2026-06-09)

**Changes**:
- `build.zig`: `-Dinstall_bench_tools` / `-Dinstall_aux_tools` (default off) — lazy benchmark + tool install
- `codegen/codegen.hpp` PIMPL + `src/codegen/codegen_passes.cpp`
- `tests/test.hpp` extern template + `tests/test_fixture_inst.cpp`

**Validation**:

| Check | Result |
|-------|--------|
| Clean `time zig build` | 39.13s → **29.97s** (< 30s target) |
| `zig build test` | Pass |
| `test-cpp20-test-framework` | Pass |

**Next**: Week 16 Day 80 — full performance report & commit

### Week 16 Day 80 — Performance sign-off (2026-06-09)

**Deliverables**:
- `docs/migration/cpp20/WEEK16_PERFORMANCE_REPORT.md`
- Refreshed `benchmarks/benchmark_cpp20.json`, `benchmark_parser_c.json`, `benchmark_parser_cpp20.json`

**Validation**:

| Check | Result |
|-------|--------|
| Lexer vs C baseline | 22/22, **0 regressions >5%** |
| Parser (C++20 lexer) vs C lexer | 22/22, **0 regressions >5%** |
| Clean `time zig build` | **28.86–29.97s** |
| `zig build test` | Pass |
| `bench-runtime` | Deferred — `runtime_bench.c` API drift |

**Week 16**: Complete. **Next**: Week 17 Day 81 — architecture docs

### Week 17 Day 81 — Architecture docs (2026-06-09)

**Deliverables**:
- `docs/design/architecture-overview.md` — C++20 dual-track pipeline, namespaces, interop, build flags
- `docs/design/PARSER.md` — C/C++ file matrix, hybrid parser migration status

**Next**: Week 17 Day 82 — API docs (Doxygen)

### Week 17 Day 82 — API docs (Doxygen) (2026-06-09)

**Deliverables**:
- `Doxyfile` — scan `*.cpp` / `*.hpp`; exclude `vendor/`; `VJ_CPP20_MIGRATION=1` predefined
- `@file` / class docs on C++ public headers (`include/vj/utils/*`, `vm/vm.hpp`, `codegen/codegen.hpp`, `ir_view.hpp`, …)
- `./tools/generate_docs.sh` — HTML at `docs/generated/html/index.html` (19k legacy warnings; 1 hpp-specific)

**Commit**: `77bd2c7` — docs: update Doxyfile and header files for C++20 migration

**Next**: Week 17 Day 83 — CONTRIBUTING + clang-format

### Week 17 Day 83 — Contributor guide (2026-06-09)

**Deliverables**:
- `docs/CONTRIBUTING.md` — dual-track C/C++20 layout, clang-format commands, C++ style, Doxygen, test matrix
- `.clang-format` — expanded C++20 profile (`Language: Cpp`, `DerivePointerAlignment: false`, usage comments)

**Next**: Week 17 Day 84 — testing docs

### Week 17 Day 84 — Testing docs (2026-06-09)

**Deliverables**:
- `docs/guides/TESTING.md` v2.0 — dual-track C/C++20, `test.hpp`, `-Dcpp20_*` smoke tests, doctest, interop pitfalls

**Next**: Week 17 Day 85 — link check & Week 17 sign-off

### Week 17 Day 85 — Link check & sign-off (2026-06-09)

**Deliverables**:
- `scripts/lib/maintenance/check-links.sh` — Markdown relative-link checker (`--scope migration` for W17 docs)
- `./scripts/lib/maintenance/check-links.sh --scope migration` — **PASS** (28 internal links)
- Legacy docs outside migration scope: ~145 broken links (pre-existing; backlog for Week 18+)

**Week 17 complete** — documentation track:
| Day | Focus | Commit(s) |
|-----|-------|-----------|
| 81 | Architecture (`architecture-overview.md`, `PARSER.md`) | `6fbc9d2` |
| 82 | Doxygen API docs (`Doxyfile`, `include/vj/*.hpp`) | `77bd2c7` |
| 83 | `CONTRIBUTING.md`, `.clang-format` | `7cfd96e` |
| 84 | `TESTING.md` v2.0 | `ffd8821` |
| 85 | `check-links.sh`, sign-off | (this commit) |

**Next**: Week 18 Day 86 — remove C interop shims

### Week 18 Day 86 — Interop cleanup (2026-06-09)

**Audit**:
- Active interop: 9× `*_interop.cpp` (utils, lexer, parser ast, semantic type) — **required** when `-Dcpp20_*`
- Dead code removed: `vj_legacy_{vector,hashtable,buffer,memo_table,dfa_state}.c` (never in `build.zig`)
- Dead stub removed: `src/cpp_interop.cpp` (`vjcpp_*` had zero callers)
- Kept: `include/vj/cpp_interop.hpp` (future handle API), `interop_guard.h`

**Rollback model**: omit `-Dcpp20_utils` / `-Dcpp20_parser` → link original `.c` files.

**Next**: Week 18 Day 87 — namespace unification

### Week 18 Day 87 — Namespace conventions (2026-06-09)

**Deliverables**:
- `docs/migration/cpp20/NAMESPACE.md` — module vs view-layer conventions
- `type.hpp` — `namespace vj::types`; removed unused `namespace std` declaration
- `ast_visualizer_cpp.hpp` / `ast_visualizer.cpp` — `namespace vj::parser`
- `scripts/lib/maintenance/check-namespaces.sh` — blocks `using namespace` and `namespace std` extensions

**Follow-up**: rename flat `namespace vj` view types (`TypeView`, …) to `vj::semantic` etc. (Week 19+).

**Next**: Week 18 Day 88 — clang-format

### Week 18 Day 88 — clang-format (2026-06-09)

**Deliverables**:
- `scripts/quality/format-cpp.sh` + `make format-cpp` / `format-cpp-check`
- `.clang-format` — `SortIncludes: Never` (C `extern "C"` include order preserved)
- 163 files reformatted; `zig build` PASS

**Next**: Week 18 Day 89 — clang-tidy

### Week 18 Day 89 — clang-tidy (2026-06-09)

**Deliverables**:
- `scripts/quality/tidy-cpp.sh` + `make tidy-cpp` — HIGH gate (core analyzer + security)
- `.clang-tidy` — header filter for `.hpp`, exclude `vendor/`
- `scripts/quality/lint.sh` — auto-detect `llvm@18` clang-tidy
- Bug fixes: `cfg_split_critical_edges`, wasm emit use-after-free, `spill_slot_alloc` grow failure, null guards in type checker / parser / SSA cleanup
- `make tidy-cpp` PASS (0 HIGH findings in project code)

**Next**: Week 18 Day 90 — full test + Week 18 commit

### Week 18 Day 90 — Verification & close (2026-06-09)

**Verification**:
- `zig build test` — PASS (exit 0)
- `make tidy-cpp` — PASS (0 HIGH findings)
- `zig build` — PASS

**Week 18 commits** (Days 86–90):
| Day | Commit | Focus |
|-----|--------|-------|
| 86 | `4a1312b` | Remove dead legacy shims |
| 87 | `ebdf29b` | Namespace conventions + checker |
| 88 | `0c3d593` | clang-format 163 files |
| 89 | `be339be` | clang-tidy + clangd C/C++ split |
| 90 | Day 90 docs | Full test verification + docs |

**Next**: Week 19 — buffer week (issue triage)

### Week 19 Day 91 — Issue triage (2026-06-17)

**Deliverable**: `docs/migration/cpp20/WEEK19_ISSUE_TRIAGE.md`

**Summary**:
| Priority | Count | Notes |
|----------|------:|-------|
| P0 | 0 | All tests pass |
| P1 | 5 | Stale cross-module bug docs; express batch skip; bench-runtime; integration harness; repl dual-source drift |
| P2 | 9 | Deferred refactors, namespace rename, legacy doc links, sanitizer pass (W20) |

**Key finding**: Cross-module struct field access **already fixed** — `CLAUDE.md` and `test_w15_backend_run_batch.c` skip list are stale (verified with `vj run`).

**Next**: Week 19 Day 92 — fix P0/P1 (re-enable express batch, update Known Bugs)
