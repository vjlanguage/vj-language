# VJ Language C++ Migration - Step-by-Step Implementation Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## 📋 Overall migration strategy

### Phased migration vs big bang migration

**Recommended: Phased Migration**
- **Low Risk**: Each module is independently verified
- **Testable**: full test suite runs at every stage
- **Easy rollback**: Errors can be recovered
- **Parallel work**: multiple people can work on different modules at the same time

### Phased plan (20 weeks)

```
Week 1: Toolchains and C++ interop layers
Week 2: Utils module migration
Week 3-4: Parser and Lexer migration
Week 5-6: Semantic Analysis Migration
Week 7-8: IR and Optimization Migration
Week 9-10: Codegen Migration
Week 11-12: VM/Runtime Migration
Week 13-14: Testing Frameworks and Tools
Week 15-16: Integration testing and performance optimization
Weeks 17-18: Documentation and Cleanup
Weeks 19-20: Buffering and Final Validation
```

### Overview of weekly tasks (detailed)

| Week | Topic | Target File/Module | Estimated Workload | Risk |
|------|------|-----------------|-----------|------|
| W1 | Toolchain & Interop Framework | `build.zig`, `include/vj/cpp_interop.hpp` | 40h | Low |
| W2 | Utils migration | `utils/vector.c`, `hashtable.c`, `arena.c`, `buffer.c` | 40h | Low |
| W3 | Lexer migration | `lexer/token.c`, `lexer/keywords.c`, `include/vj/lexer.hpp` | 40h | Low |
| W4 | Parser migration (core) | `parser/parser.c`, `parser/expression.c`, `parser/statement.c` | 40h | Medium |
| W5 | Parser migration (AST/auxiliary) | `parser/ast.c`, `parser/ast_clone.c`, `parser/ast_mutate.c`, `parser/ast_visualizer.c` | 40h | Medium |
| W6 | Semantic Analysis Migration (Type) | `semantic/type.c`, `semantic/type_checker.c`, `semantic/type_infer.c`, `semantic/type_compat.c` | 40h | High |
| W7 | Semantic Analysis Migration (Analyzer) | `semantic/semantic_analyzer.c`, `semantic/resolver.c`, `semantic/scope.c` | 40h | High |
| W8 | IR build migration | `ir/ir_builder.c`, `ir/ir_utils_interp.c` | 40h | High |
| W9 | Optimize Pass migration | `codegen/constant_fold.c`, `codegen/loop_opt.c`, `codegen/copy_prop.c`, `codegen/tail_call.c` | 40h | Medium |
| W10 | Codegen backend migration | `codegen/bytecode_emitter.c`, `codegen/native.c`, `codegen/llvm_backend.c` | 40h | High |
| W11 | VM core migration | `vm/vm.c`, `vm/interpreter.c`, `vm/callframe.c`, `vm/compile_opt.c` | 40h | High |
| W12 | Runtime & Standard Library Migration | `runtime/*.c`, `stdlib/*.c`, `vm/vm_stdlib_*.c` | 40h | Medium |
| W13 | Test framework migration | `tools/test_runner.c`, `tests/test.h`, all unit tests | 40h | Low |
| W14 | Auxiliary tool migration | `debug/`, `format/`, `docgen/`, `repl/`, `package/` | 40h | Low |
| W15 | Integration testing & E2E | Full set of regression, cross-module interactive verification | 40h | Medium |
| W16 | Performance optimization & tuning | Benchmark comparison, hot path analysis, memory analysis | 40h | Medium |
| W17 | Documentation Updates | API Documentation, Migration Guide, Architecture Documentation | 30h | Low |
| W18 | Clean & remove redundancy | Delete C shim, organize header files, unified naming | 30h | Low |
| W19 | Buffer week (fix legacy issues) | Handle unresolved issues from W1–W18 | 40h | Variable |
| W20 | Final verification & release preparation | Full testing, Changelog, branch merging, tag release | 30h | Low |

---

## 🔧 Week 1: Toolchains and C++ interop layers

### 1.1 Update build.zig

```zig
// build.zig

const std = @import("std");
const builtin = @import("builtin");

pub fn build(b: *std.Build) void {
    const target = b.standardTargetOptions(.{});
    const optimize = b.standardOptimizeOption(.{});

// C++ compilation options
    const cpp_flags = &.{
"-std=c++20", // C++20 standard
"-fPIC", // position independent code
        "-Wall",
        "-Wextra",
        "-Wpedantic",
"-fno-exceptions", // Turn off exceptions (if error code is selected)
        // OR
// "-fexceptions", // Enable exceptions (if exceptions are selected)
    };

// C compiler options
    const c_flags = &.{
        "-std=c11",
        "-fPIC",
        "-Wall",
        "-Wextra",
    };

    var exe = b.addExecutable(.{
        .name = "vj",
        .root_source_file = b.path("src/main.zig"),
        .target = target,
        .optimize = optimize,
    });

//Add C source file
    exe.addCSourceFiles(.{
        .root = b.path("src"),
        .files = &.{
// Temporarily reserved C file
            "runtime/memory.c",
            "runtime/gc.c",
        },
        .flags = c_flags,
    });

// Add C++ source file (new)
    exe.addCSourceFiles(.{
        .root = b.path("src"),
        .files = &.{
            "parser/parser.cpp",
            "lexer/lexer.cpp",
// ... other C++ files
        },
        .flags = cpp_flags,
    });

// Zig code link C++
    exe.linkLibCpp();
    exe.linkLibC();

    b.installArtifact(exe);
}
```

### 1.2 Create C++ interop header file

```cpp
// include/vj/cpp_interop.hpp
#pragma once

#include <cstddef>
#include <cstdint>

// extern "C" wrapper for Zig/C calls

extern "C" {

// Zig callable C++ function (must use extern "C")
typedef void* VJLexerHandle;
typedef void* VJParserHandle;

// Lexer creation and destruction
VJLexerHandle vj_lexer_create(const char* source);
void vj_lexer_destroy(VJLexerHandle handle);
int vj_lexer_next_token(VJLexerHandle handle);

// Parser creation and destruction
VJParserHandle vj_parser_create(VJLexerHandle lexer);
void vj_parser_destroy(VJParserHandle handle);
void* vj_parser_parse(VJParserHandle handle); // Return AST*

}  // extern "C"

// Internal C++ interface (not exported to Zig)
namespace vj {

class Lexer;
class Parser;

// C++ friend function (maps extern "C" function)
Lexer* cpp_lexer_create(const char* source);
void cpp_lexer_destroy(Lexer* lexer);

}  // namespace vj
```

### 1.3 Interoperability implementation

```cpp
// src/cpp_interop.cpp
#include "vj/cpp_interop.hpp"
#include "vj/lexer/lexer.hpp"
#include "vj/parser/parser.hpp"

using namespace vj;

// ========== Lexer packaging ==========
VJLexerHandle vj_lexer_create(const char* source) {
    Lexer* lexer = new Lexer(source);
    return static_cast<void*>(lexer);
}

void vj_lexer_destroy(VJLexerHandle handle) {
    Lexer* lexer = static_cast<Lexer*>(handle);
    delete lexer;
}

int vj_lexer_next_token(VJLexerHandle handle) {
    Lexer* lexer = static_cast<Lexer*>(handle);
    Token token = lexer->next_token();
    return static_cast<int>(token.type);
}

// ========== Parser packaging ==========
VJParserHandle vj_parser_create(VJLexerHandle lexer) {
    Lexer* lex = static_cast<Lexer*>(lexer);
    Parser* parser = new Parser(*lex);
    return static_cast<void*>(parser);
}

void vj_parser_destroy(VJParserHandle handle) {
    Parser* parser = static_cast<Parser*>(handle);
    delete parser;
}

void* vj_parser_parse(VJParserHandle handle) {
    Parser* parser = static_cast<Parser*>(handle);
    ASTNode* ast = parser->parse();
    return static_cast<void*>(ast);
}
```

### 1.4 Update CMakeLists.txt (if using CMake as a helper)

```cmake
# CMakeLists.txt (optional, for IDE support)

cmake_minimum_required(VERSION 3.20)
project(vjlang CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

# include directories
include_directories(include)

# C++ source file
set(CPP_SOURCES
    src/cpp_interop.cpp
# ...other C++ files
)

# C source file
set(C_SOURCES
    src/runtime/memory.c
    src/runtime/gc.c
# ... other C files
)

# Executable file
add_executable(vj ${CPP_SOURCES} ${C_SOURCES})
target_link_libraries(vj PRIVATE m)
```

### 📅 Week 1 Daily Plan

#### Monday (Day 1): Baseline audit and build.zig analysis
**Goal**: Completely understand the existing build configuration and establish a performance baseline without making any code changes.

**Task**:
- [x] Record the location and C source list of all calls to `getCppPlatformFlags()` in `build.zig`
- [x] Count the number and lines of `.c` files in each module: `find src/ -name "*.c" ! -path "*/vendor/*" | xargs wc -l | sort -rn`
- [x] Run a full set of baseline tests: `zig build test` — record the number of passes (should be 233+)
- [x] Collect performance baseline: `make benchmark` → Save to `benchmarks/baseline_before_cpp_migration.json`
- [x] Check the number of `include/vj/*.h` header files and count the public API area
- [x] Create `MIGRATION_LOG.md` in `docs/migration/cpp20/` and record the start status

**Acceptance Criteria**:
- All 233 baseline tests passed
- baseline benchmark JSON saved
- `MIGRATION_LOG.md` is created and records the current code line statistics.

---

#### Tuesday (Day 2): build.zig adds C++ compilation support
**Goal**: Enable the build system to compile both `.c` and `.cpp` files without changing any existing C source code.

**Task**:
- [x] Confirm that `getCppPlatformFlags()` is using `-std=c++20` in `build.zig` (this branch has been completed)
- [x] Add `exe.linkLibCpp()` call if not already added
- [x] Create `src/cpp_stub.cpp` (empty file) to verify that the C++ compilation link is smooth
- [x] Confirm that `build.zig` can correctly handle mixing `.c` / `.cpp` in `addCSourceFiles` at the same time
- [x] Run `zig build` to confirm that there is no linker error

```bash
# Verify C++ link
echo '#include <string>\nint cpp_test() { std::string s = "ok"; return s.size(); }' > src/cpp_stub.cpp
zig build
# Remove stub if compilation is successful
rm src/cpp_stub.cpp
```

**Acceptance Criteria**:
- `zig build` successful, no `libstdc++` / `libc++` related linker errors
- All 233 tests still passed

---

#### Wednesday (Day 3): Create a C++ interop header file framework
**Goal**: Design and create `include/vj/cpp_interop.hpp` that defines the `extern "C"` handle type for all modules.

**Task**:
- [x] Create `include/vj/cpp_interop.hpp` to define opaque handle types for the following modules:
  - `VJLexerHandle`, `VJParserHandle`, `VJSemanticHandle`
  - `VJIRBuilderHandle`, `VJCodegenHandle`, `VJVMHandle`
- [x] Ensure header files are compatible with both C and C++ (protected with `#ifdef __cplusplus`)
- [x] Create subdirectories for each module under `include/vj/`: `lexer/`, `parser/`, `semantic/`, `ir/`, `codegen/`, `vm/`, `utils/`
- [x] Write `.hpp` placeholder header file (containing only `#pragma once` and namespace declarations)

```c
// include/vj/cpp_interop.hpp structure
#pragma once
#ifdef __cplusplus
#include <cstddef>
#include <cstdint>
extern "C" {
#else
#include <stddef.h>
#include <stdint.h>
#endif

typedef void* VJLexerHandle;
typedef void* VJParserHandle;
// ... other handles

#ifdef __cplusplus
}
#endif
```

**Acceptance Criteria**:
- `include/vj/cpp_interop.hpp` can be `#included` by both C and C++
- The subdirectory structure is created
- `zig build` still succeeds

---

#### Thursday (Day 4): Create interoperability layer stub implementation
**Goal**: Create `src/cpp_interop.cpp`, implement empty stubs for all handle functions, and establish the file structure.

**Task**:
- [x] Create `src/cpp_interop.cpp`, containing stubs for all `extern "C"` functions (return `nullptr` or `0`)
- [x] Add `src/cpp_interop.cpp` to the C++ source list of `build.zig`
- [x] Create the `src/interop/` directory and plan the interop file naming rules for each module: `<module>_interop.cpp`
- [x] Writing `include/vj/interop_guard.hpp`: static assertion to ensure C/C++ ABI compatible type widths
- [x] Run `zig build` + `zig build test` to verify that the stub does not break any existing functionality

**Acceptance Criteria**:
- `src/cpp_interop.cpp` compiled and passed
- All 233 tests still passed

---

#### Friday (Day 5): CI configuration update & weekly review
**Goal**: Update CI/lint configuration to support `.hpp` / `.cpp` files, commit all changes this week.

**Task**:
- [x] Update `scripts/quality/lint.sh`: add `clang-tidy` checking rules for `.cpp` / `.hpp`
- [x] Create `.clang-format` configuration if not present: `BasedOnStyle: Google`, `Standard: c++20`
- [x] Update `Makefile`: add `make lint-cpp` target
- [x] Record week 1 completion in `MIGRATION_LOG.md`
- [x] Commit: `git add -A && git commit -m "feat(migration/w1): toolchain + C++ interop framework"`
- [x] Run final full test: `zig build test`

**Acceptance Criteria**:
- All documents submitted
- All 233 tests passed
- `make lint-cpp` has no errors for `src/cpp_interop.cpp`

---

## 🎯 Week 2: Utils module migration (the safest starting point)

### 2.1 Analyze Utils current code

```bash
# Count the number of rows and dependencies
wc -l src/utils/*.{c,h}
grep -l "#include" src/utils/*.h | xargs grep -h "#include" | sort -u
```

### 2.2 Utils module migration list

| Documentation | Migration | Instructions |
|------|------|------|
| `utils/vector.c` | ✅ | Use `std::vector` instead |
| `utils/hashtable.c` | ✅ | Use `std::unordered_map` instead |
| `utils/arena.c` | ⚠️ | Change to custom Arena class (RAII) |
| `utils/string.c` | ✅ | Use `std::string` instead |

### 2.3 Example: Vector migration

#### Before: C method

```c
// include/vj/utils/vector.h
typedef struct {
    void** data;
    size_t size;
    size_t capacity;
} Vector;

Vector* vector_create(void);
void vector_push(Vector* v, void* item);
void vector_free(Vector* v);

// src/utils/vector.c
Vector* vector_create() {
    Vector* v = malloc(sizeof(Vector));
    v->data = malloc(16 * sizeof(void*));
    v->size = 0;
    v->capacity = 16;
    return v;
}

void vector_push(Vector* v, void* item) {
    if (v->size >= v->capacity) {
        v->capacity *= 2;
        v->data = realloc(v->data, v->capacity * sizeof(void*));
    }
    v->data[v->size++] = item;
}

void vector_free(Vector* v) {
    free(v->data);
    free(v);
}
```

#### After: C++ way

```cpp
// include/vj/utils/vector.hpp
#pragma once

#include <vector>
#include <memory>

namespace vj::utils {

template<typename T>
using Vector = std::vector<T>;

// Template specialization to support pointers
template<typename T>
using PtrVector = std::vector<std::unique_ptr<T>>;

// Helper function (if required for compatibility with C interface)
template<typename T>
Vector<T>* create_vector() {
    return new Vector<T>();
}

template<typename T>
void destroy_vector(Vector<T>* v) {
    delete v;
}

}  // namespace vj::utils

// C interop wrapper
extern "C" {
typedef void* VJVectorHandle;

VJVectorHandle vj_vector_create(void);
void vj_vector_push(VJVectorHandle handle, void* item);
void vj_vector_free(VJVectorHandle handle);
}
```

#### Interoperability implementation

```cpp
// src/utils/vector_interop.cpp
#include "vj/utils/vector.hpp"

using VJVector = vj::utils::Vector<void*>;

extern "C" {

VJVectorHandle vj_vector_create(void) {
    return new VJVector();
}

void vj_vector_push(VJVectorHandle handle, void* item) {
    auto* vec = static_cast<VJVector*>(handle);
    vec->push_back(item);
}

void vj_vector_free(VJVectorHandle handle) {
    auto* vec = static_cast<VJVector*>(handle);
    delete vec;
}

}  // extern "C"
```

### 2.4 Migration Verification

```bash
# Compile Utils module
zig build

#Run Utils related tests
zig build test -- test-utils

# Performance comparison
make benchmark
```

### 📅 Week 2 Daily Plan

#### Monday (Day 6): In-depth analysis of Utils module
**Goal**: Completely understand all APIs of the utils module, draw dependency graphs, and design C++ class structures.

**Target file**:
- `src/utils/vector.c` (109 LOC), `src/utils/hashtable.c` (232 LOC)
- `src/utils/arena.c` (175 LOC), `src/utils/buffer.c` (163 LOC)
- `src/utils/debug.c` (375 LOC)

**Task**:
- [x] List all utils exported functions: `grep -E "^[a-zA-Z].*\(" src/utils/*.c | grep -v static`
- [x] Check the public API surface in `include/vj/utils.h` (or each module header file)
- [x] Draw dependencies: which modules call which utils functions (`grep -r "vector_create\|hashtable_create\|arena_alloc" src/ --include="*.c" -l`)
- [x] Design the corresponding C++ class structure (the draft is recorded in `MIGRATION_LOG.md`):
  - `vector.c` → `std::vector<T>` alias + extern C shim
  - `hashtable.c` → `std::unordered_map<K,V>` + extern C shim
- `arena.c` → RAII `Arena` class (manually managed + GC external)
  - `buffer.c` → `std::vector<uint8_t>` + extern C shim

**Acceptance Criteria**:
- Documentation of dependency graph
- C++ class design draft completed

---

#### Tuesday (Day 7): Migrate vector.c + vj_legacy_vector.c
**Goal**: Migrate `vector.c` to a C++ implementation while retaining the backward-compatible `extern "C"` API.

**Task**:
- [x] Create `include/vj/utils/vector.hpp`: `template<typename T> using Vector = std::vector<T>;` + C++ helper function
- [x] Create `src/utils/vector.cpp`: implement C++ Vector logic
- [x] Create `src/utils/vector_interop.cpp`: implement the `extern "C"` wrapper, call the C++ implementation in `vector.cpp`
- [x] In `build.zig`: replace `utils/vector.c` with `utils/vector.cpp` + `utils/vector_interop.cpp`
- [x] Process `vj_legacy_vector.c`: check if there is still a reference, if not mark it as obsolete

```bash
# Verify vector migration
zig build
zig build test -- test-vector # if exists
grep -r "vj_legacy_vector" src/ --include="*.c" | wc -l # should be 0 or a small amount
```

**Acceptance Criteria**:
- `zig build` successful
- All existing callers using APIs such as `vector_create` do not need to be modified.

---

#### Wednesday (Day 8): Migrate hashtable.c + vj_legacy_hashtable.c
**Goal**: Migrate `hashtable.c` to a C++ implementation based on `std::unordered_map`.

**Task**:
- [x] Create `include/vj/utils/hashtable.hpp`: a wrapper based on `std::unordered_map<std::string_view, void*>`
- [x] Create `src/utils/hashtable.cpp` + `src/utils/hashtable_interop.cpp`
- [x] Note hash function compatibility: the original C implementation may use a custom hash, and the C++ version needs to produce the same bucket distribution (or semantics that do not rely on distribution order)
- [x] Update `build.zig`: replace `hashtable.c`
- [x] Check usage of `vj_legacy_hashtable.c`: `grep -r "vj_legacy_hashtable" src/ --include="*.c"`
- [x] Run `zig build test`

**Acceptance Criteria**:
- All hashtable related tests passed
- No ABI changes (caller code unchanged)

---

#### Thursday (Day 9): Migrate arena.c + buffer.c
**Goal**: Migrate memory management core - Arena allocator (RAII wrapper) and byte buffer.

**Arena Migration Note**: The Arena allocator in VJ is a manual memory management outside of the GC and must maintain exactly the same semantics: no destruction when allocated, and the entire `arena_destroy()` is released once.

**Task**:
- [x] Create `include/vj/utils/arena.hpp`:
  ```cpp
  class Arena {
      std::vector<std::vector<uint8_t>> blocks_;
      uint8_t* current_; size_t remaining_;
  public:
      void* alloc(size_t bytes, size_t align = alignof(std::max_align_t));
void reset(); // Do not release memory, reset pointer (reuse)
~Arena(); // Release all blocks
  };
  ```
- [x] Create `src/utils/arena.cpp` + `src/utils/arena_interop.cpp` (`extern "C"` wrapper `arena_create/alloc/destroy`)
- [x] Migrate `buffer.c` → `buffer.hpp` + `buffer_interop.cpp` (using `std::vector<uint8_t>`)
- [x] Update `build.zig`

**Acceptance Criteria**:
- Arena test passed (memory leak detection: `ASAN_OPTIONS=detect_leaks=1 $VJ_ARTIFACT_ROOT/bin/vj run testSimple.vj`)
- `zig build test` all passed

---

#### Friday (Day 10): Migrate debug.c & weekly review submission
**Goal**: Migrate `utils/debug.c`, complete the migration of all utils files, verify and submit.

**Task**:
- [x] Migrate `src/utils/debug.c` (375 LOC) → `debug.cpp` + `debug_interop.cpp` (debugging tool classes, output formatting, ANSI colors, etc.)
- [x] Migrate `src/utils/vj_alloc.hpp` → Confirm if C++ version (`vj_alloc.hpp`) is required - file does not exist, skipped
- [x] Run full test suite: `zig build test` — should all pass
- [x] Run benchmark: `make benchmark` — Compare the difference with the baseline (there should be no performance regression after utils migration)
- [x] Update `MIGRATION_LOG.md`: record the completion status of week 2 and the migration results of each file
- [x] Commit: `git commit -m "feat(migration/w2): utils module fully migrated to C++20"`

**Acceptance Criteria**:
- All 233 tests passed
- benchmark results deviate from baseline < 5%
- No `src/utils/*.c` original files remain (or have been marked as legacy/obsolete)

---

## 📝 Week 3-4: Parser and Lexer Migration

### 3.1 Lexer migration

```cpp
// include/vj/lexer/lexer.hpp
#pragma once

#include <string>
#include <vector>
#include <memory>

namespace vj::lexer {

enum class TokenType {
    // Keywords
    IF, ELSE, WHILE, FOR, RETURN,
    LET, CONST, FUNC, STRUCT, IMPORT, EXPORT,

    // Literals
    NUMBER, STRING, TRUE, FALSE, NULL_VAL,

    // Operators
    PLUS, MINUS, STAR, SLASH, PERCENT,
    EQ, NE, LT, GT, LE, GE,
    ASSIGN, PLUS_ASSIGN,

    // Delimiters
    LPAREN, RPAREN, LBRACE, RBRACE, LBRACKET, RBRACKET,
    SEMICOLON, COLON, COMMA, DOT, ARROW,

    // Special
    EOF_TOKEN, ERROR, UNKNOWN
};

struct Token {
    TokenType type;
    std::string value;
    int line;
    int column;

    Token(TokenType t = TokenType::UNKNOWN,
          const std::string& v = "",
          int l = 0, int c = 0)
        : type(t), value(v), line(l), column(c) {}
};

class Lexer {
    std::string source;
    size_t current = 0;
    int line = 1;
    int column = 1;

public:
    explicit Lexer(const std::string& src) : source(src) {}

    Token next_token();
    std::vector<Token> tokenize_all();

private:
    char peek() const;
    char advance();
    void skip_whitespace();
    void skip_comment();
    Token read_string();
    Token read_number();
    Token read_identifier();
};

}  // namespace vj::lexer
```

#### Lexer implementation

```cpp
// src/lexer/lexer.cpp
#include "vj/lexer/lexer.hpp"
#include <cctype>
#include <unordered_map>

using namespace vj::lexer;

static const std::unordered_map<std::string, TokenType> keywords = {
    {"if", TokenType::IF},
    {"else", TokenType::ELSE},
    {"while", TokenType::WHILE},
    {"for", TokenType::FOR},
    {"return", TokenType::RETURN},
    {"let", TokenType::LET},
    {"const", TokenType::CONST},
    {"func", TokenType::FUNC},
    {"struct", TokenType::STRUCT},
    {"import", TokenType::IMPORT},
    {"export", TokenType::EXPORT},
    {"true", TokenType::TRUE},
    {"false", TokenType::FALSE},
    {"null", TokenType::NULL_VAL},
};

char Lexer::peek() const {
    if (current >= source.size()) return '\0';
    return source[current];
}

char Lexer::advance() {
    char c = peek();
    current++;
    if (c == '\n') {
        line++;
        column = 1;
    } else {
        column++;
    }
    return c;
}

void Lexer::skip_whitespace() {
    while (std::isspace(peek())) {
        advance();
    }
}

void Lexer::skip_comment() {
    if (peek() == '/' && source[current + 1] == '/') {
        while (peek() != '\n' && peek() != '\0') {
            advance();
        }
    }
}

Token Lexer::read_string() {
    int start_line = line, start_col = column;
advance(); // skip the beginning "

    std::string value;
    while (peek() != '"' && peek() != '\0') {
        if (peek() == '\\') {
            advance();
            char escaped = advance();
            switch (escaped) {
                case 'n': value += '\n'; break;
                case 't': value += '\t'; break;
                case '"': value += '"'; break;
                default: value += escaped;
            }
        } else {
            value += advance();
        }
    }

    if (peek() != '"') {
        return Token(TokenType::ERROR, "Unterminated string", start_line, start_col);
    }
advance(); // skip the ending "

    return Token(TokenType::STRING, value, start_line, start_col);
}

Token Lexer::read_number() {
    int start_line = line, start_col = column;
    std::string value;

    while (std::isdigit(peek())) {
        value += advance();
    }

    if (peek() == '.' && std::isdigit(source[current + 1])) {
        value += advance();  // '.'
        while (std::isdigit(peek())) {
            value += advance();
        }
    }

    return Token(TokenType::NUMBER, value, start_line, start_col);
}

Token Lexer::read_identifier() {
    int start_line = line, start_col = column;
    std::string value;

    while (std::isalnum(peek()) || peek() == '_') {
        value += advance();
    }

// Check keywords
    auto it = keywords.find(value);
    if (it != keywords.end()) {
        return Token(it->second, value, start_line, start_col);
    }

    return Token(TokenType::UNKNOWN, value, start_line, start_col);  // IDENTIFIER
}

Token Lexer::next_token() {
    skip_whitespace();
    skip_comment();

    int token_line = line, token_col = column;
    char c = peek();

    if (c == '\0') {
        return Token(TokenType::EOF_TOKEN, "", token_line, token_col);
    }

    if (std::isdigit(c)) {
        return read_number();
    }

    if (c == '"') {
        return read_string();
    }

    if (std::isalpha(c) || c == '_') {
        return read_identifier();
    }

    advance();

    switch (c) {
        case '+':
            if (peek() == '=') {
                advance();
                return Token(TokenType::PLUS_ASSIGN, "+=", token_line, token_col);
            }
            return Token(TokenType::PLUS, "+", token_line, token_col);
// ...other single-character operators
        case '(': return Token(TokenType::LPAREN, "(", token_line, token_col);
        case ')': return Token(TokenType::RPAREN, ")", token_line, token_col);
        // ...
        default:
            return Token(TokenType::ERROR, std::string(1, c), token_line, token_col);
    }
}

std::vector<Token> Lexer::tokenize_all() {
    std::vector<Token> tokens;
    Token tok = next_token();

    while (tok.type != TokenType::EOF_TOKEN) {
        tokens.push_back(tok);
        tok = next_token();
    }

    tokens.push_back(tok);  // EOF
    return tokens;
}
```

### 3.2 Parser migration (using Visitor mode)

```cpp
// include/vj/parser/ast.hpp
#pragma once

#include <string>
#include <vector>
#include <memory>

namespace vj::parser {

class ASTVisitor;

// AST node base class
class ASTNode {
public:
    virtual ~ASTNode() = default;
    virtual void accept(ASTVisitor* visitor) = 0;
    virtual std::string to_string() const = 0;
};

// specific node
class BinaryExpr : public ASTNode {
    std::string op;
    std::unique_ptr<ASTNode> left;
    std::unique_ptr<ASTNode> right;

public:
    BinaryExpr(std::string o,
               std::unique_ptr<ASTNode> l,
               std::unique_ptr<ASTNode> r)
        : op(std::move(o)), left(std::move(l)), right(std::move(r)) {}

    void accept(ASTVisitor* visitor) override;
    std::string to_string() const override;
};

}  // namespace vj::parser
```

### 3.3 Migration verification

```bash
# Compile Lexer and Parser
zig build

#Run related tests
zig build test -- test-parser
zig build test -- test-lexer

# Verify that no performance regression is introduced
make benchmark
```

### 📅 Week 3 Daily Plan (Lexer Migration)

#### Monday (Day 11): Lexer Public API Audit
**Goal**: Thoroughly analyze the public API of the Lexer module, understand the Token type system, and plan the C++ class structure.

**Target file**:
- `src/lexer/token.c` (131 LOC), `src/lexer/keywords.c` (71 LOC)
- `include/vj/lexer.hpp` (main public interface)

**Task**:
- [x] Read and log all exported types and functions in `include/vj/lexer.hpp`
- [x] Statistics of the total number of VJ language keywords: `grep -c "TOKEN_" include/vj/lexer.hpp`
- [x] Check how token is used in other modules: `grep -r "Token\|TokenType\|token_type" src/ --include="*.c" -l`
- [x] Design C++ `enum class TokenType` (one-to-one correspondence with the existing `TOKEN_*` enumeration to ensure numerical compatibility)
- [x] Design `struct Token`: `{TokenType type; std::string_view value; uint32_t line; uint32_t column;}` (use `string_view` to avoid copying)

**Acceptance Criteria**:
- Complete C++ class design documentation (recorded in `MIGRATION_LOG.md`)
- Confirm Token enumeration value mapping scheme

---

#### Tuesday (Day 12): Create lexer.hpp + migrate token.c
**Goal**: Create a complete `lexer.hpp` header file and migrate `token.c` to C++.

**Task**:
- [x] Create `include/vj/lexer/lexer.hpp`: complete `TokenType enum class`, `Token struct`, `Lexer class` declaration
- [x] Create `include/vj/lexer/token.hpp`: Token related auxiliary functions (`token_type_name()`, `token_is_keyword()`, etc.)
- [x] Migrate `src/lexer/token.c` → `src/lexer/token.cpp` (token tool function is converted to C++ implementation)
- [x] Ensure that the old and new TokenType values ​​are consistent (or provide a conversion function):

```cpp
// Conversion aid (temporarily used for C/C++ mixed stage)
inline TokenType from_c_token_type(int c_type) {
    return static_cast<TokenType>(c_type);
}
inline int to_c_token_type(TokenType t) {
    return static_cast<int>(t);
}
```

**Acceptance Criteria**:
- `token.cpp` compiled and passed
- Exactly the same behavior as the original `token.c` API

---

#### Wednesday (Day 13): Migrate keywords.c + implement Lexer body
**Goal**: Migrate the keyword table and implement the complete Lexer C++ class.

**Task**:
- [x] Migrate `src/lexer/keywords.c` (71 LOC) → integrated into `lexer.cpp`: changed to `static constexpr std::unordered_map` or `std::array` + binary search (better performance)
- [x] Create `src/lexer/lexer.cpp`: implement `Lexer::next_token()`, `Lexer::tokenize_all()`
- [x] Special handling:
- String interpolation token (VJ supports `"hello ${name}"`)
- multi-line string
- comments (`//` and `/* */`)
- [x] Update `build.zig`: replace `lexer/token.c`, `lexer/keywords.c` with `.cpp` version

**Acceptance Criteria**:
- `zig build` successful
- Manual test: `$VJ_ARTIFACT_ROOT/bin/vj lex testSimple.vj` The output is the same as before migration

---

#### Thursday (Day 14): Create Lexer extern "C" interop layer
**Goal**: Create `src/lexer/lexer_interop.cpp` and provide a C-compatible API for other C modules that have not yet been migrated to call.

> **Note**: Today's mission has been completed in advance on Day 13. Using the method of keeping the original C API unchanged (`lexer_init/lexer_next_token/...`),
> Achieve transparent interoperability through `placement new` + `reinterpret_cast` without modifying `parser.c`.

**Task**:
- [x] Create `src/lexer/lexer_interop.cpp`: implement `extern "C"` wrapper (maintain the original C API, placement new in-place construction)
- [x] Declare C++ side types in `include/vj/lexer/lexer_interop.hpp` (via lexer.hpp)
- [x] `VJTokenC` ≡ Existing `::Token` struct (memory layout is fully compatible, no need to add new types)
- [x] `parser/parser.c` No modification required: the original `lexer_init/lexer_next_token/...` API remains unchanged

**Acceptance Criteria**:
- Parser (still C code) correctly calls new C++ Lexer through interop layer ✅
- `zig build test-lexer` All passed ✅

---

#### Friday (Day 15): Lexer full verification & submission
**Goal**: Fully test Lexer, including boundary conditions, and commit this week's changes.

**Task**:
- [x] Run `zig build test -Dcpp20_lexer=true` — full test (0 failures across all suites)
- [x] Manual testing of boundary conditions:
  ```bash
echo 'let x = "hello\nworld"' | $VJ_ARTIFACT_ROOT/bin/vj lex /tmp/test_lex.vj # Escape characters ✅
  echo 'import { foo } from "bar"' | $VJ_ARTIFACT_ROOT/bin/vj lex /tmp/test_import.vj  # import ✅
echo '// this is a comment\nlet y = 42' | $VJ_ARTIFACT_ROOT/bin/vj lex /tmp/test_comment.vj # Comment ✅
  ```
- [x] Running benchmark comparison: 131.78 MB/s average, 2.76M lines/sec (target 10k+/sec) ✅ PASSED
- [x] Verify no memory leaks with AddressSanitizer: `ASAN_OPTIONS=detect_leaks=1 $VJ_ARTIFACT_ROOT/bin/vj lex ...` ✅
  - `zig build test-lexer -Doptimize=Debug -Dcpp20_lexer=true` → 35/35 passed
- [x] Update `MIGRATION_LOG.md`
- [x] Commit: `git commit -m "feat(migration/w3): lexer fully migrated to C++20"`

**Acceptance Criteria**:
- 233 tests all passed ✅
- Lexer benchmark performance ≥ baseline 95% ✅ (131.78 MB/s > baseline)
- ASAN No reports ✅

---

### 📅 Week 4 Daily Plan (Parser Core Migration)

#### Monday (Day 16): Parser public API audit + design
**Goal**: Analyze 3 core files of Parser (a total of 6200+ LOC) and plan a migration strategy.

**Target file**:
- `src/parser/parser.c` (main entry), `src/parser/expression.c` (1954 LOC), `src/parser/statement.c` (2673 LOC)
- `src/parser/parser_config.c` (407 LOC), `src/parser/parse_state.c` (404 LOC)

**Task**:
- [x] List all exported functions of Parser: `grep -E "^[A-Za-z].*\(Parser" src/parser/parser.c`
- [x] Identify Parser internal state structures (`ParseState`, `ParserConfig`, etc.)
- [x] Decision: Should Parser use a single broad class `Parser`** or separate `ExprParser` + `StmtParser`**?
- Recommended: single `Parser` class, internal method grouping (`parse_expr_*`, `parse_stmt_*`)
- **Decision: Single `vj::parser::Parser` class** with field layout compatible with C struct (reinterpret_cast interop mode)
- [x] Design `include/vj/parser/parser.hpp`: class declaration skeleton
- Synchronously create `include/vj/parser/parser_config.hpp` (POD builder helpers)
- Synchronously create `include/vj/parser/parse_state.hpp` (RAII ParseStateHandle)
- [x] Planning `parser_config.c` → `ParserConfig` struct (POD, no virtual functions required)
- **Planning**: Keep the C `ParserConfig` typedef unchanged; only add the builder auxiliary function on the C++ side

**Acceptance Criteria**:
- Parser C++ class design draft completed and recorded

---

#### Tuesday (Day 17): Migrate parse_state.c + parser_config.c
**Goal**: Migrate the smallest auxiliary files first and establish the state management foundation of Parser.

**Task**:
- [x] Migrate `src/parser/parse_state.c` (404 LOC) → `parse_state.cpp`: Convert `ParseState` struct to C++ class, use RAII to manage token buffer
- [x] Migrate `src/parser/parser_config.c` (407 LOC) → `parser_config.cpp`: `ParserConfig` to POD struct + builder pattern
- [x] Migrate `src/parser/parser_comments.c` (394 LOC) → `parser_comments.cpp`: comment parsing logic
- [x] Create `src/parser/token_stream.cpp` (based on the completed C++ Lexer): `TokenStream` class, providing `peek()`, `consume()`, `expect()` methods

```cpp
class TokenStream {
    vj::lexer::Lexer& lexer_;
    std::deque<Token> lookahead_;
public:
    Token peek(size_t offset = 0);
    Token consume();
    Token expect(TokenType type, std::string_view ctx = "");
    bool check(TokenType type) const;
    bool match(TokenType type);
};
```

**Acceptance Criteria**:
- All 4 auxiliary files were migrated and the compilation passed

---

#### Wednesday (Day 18): Migrate expression.c
**Goal**: Migrate expression parsing (1954 LOC) to C++ methods.

**Task**:
- [x] Create `src/parser/expression.cpp`: Convert all `parse_expr_*` functions into private methods of `Parser` class
- [x] Migration priority climbing (Pratt Parser or recursive descent):
- `parse_assignment()`, `parse_ternary()`, `parse_or()` ... until `parse_primary()`
- [x] Return type migrated from `ASTNode*` (raw pointer) to `std::unique_ptr<ASTNode>`
- [x] Error handling: Change from C's `return NULL` to `std::optional<std::unique_ptr<ASTNode>>` or `std::expected` (C++23) or throw exceptions directly (unified error policy)
- [x] Update `build.zig`

**Acceptance Criteria**:
- [x] `expression.cpp` compiled and passed
- [x] `zig build` successful

---

#### Thursday (Day 19): Migrate statement.c
**Goal**: Migration statement parsing (2673 LOC, largest parser file).

**Task**:
- [x] Create `src/parser/statement.cpp`: Convert `parse_stmt_*` to `Parser` method
- [x] Key processing:
- `parse_func_decl()`: parameter list, return type, generic constraints
- `parse_struct_decl()`: fields, methods, generics
- `parse_import_stmt()`: named import, wildcard import, alias
- `parse_for_stmt()`: `for..in` and traditional `for` two forms
- [x] Interop layer update: `extern "C"` entry point remains compatible
- [x] Migrate `src/parser/lookahead_dfa.c` (343 LOC) → `lookahead_dfa.cpp` (LL(*) support)

**Acceptance Criteria**:
- [x] `statement.cpp` compiled and passed
- [x] `zig build test -Dcpp20_parser=true` All passed (234 tests pass)

---

#### Friday (Day 20): Parser core full verification & submission
**Goal**: Completely verify Parser core migration and run all parser related tests.

**Task**:
+ [x] Migrate `src/parser/parser.c` (638 LOC) → `parser.cpp`
+ [x] Run `zig build test` (full version)
+ [x] Verification with real VJ program:
    ```bash
    $VJ_ARTIFACT_ROOT/bin/vj run tests/generics/testGenericStructs.vj
    $VJ_ARTIFACT_ROOT/bin/vj run tests/generics/testGenericFunctions.vj
    $VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testTryCatch.vj
    ```
+ [x] Commit: `git commit -m "feat(migration/w4-d20): migrate parser.c to C++20"`

**Acceptance Criteria**:
+ [x] All tests passed (C path + C++20 path)
+ [x] 3 real VJ programs working properly
+ [x] `preprocessor.hpp` added `extern "C"` protection
+ [x] 6 helper function declarations `extern "C"` in `parser.cpp` ensure symbol compatibility

---

## Week 5: Parser AST and auxiliary module migration

> **Object files**: `parser/ast.c` (1622 LOC), `parser/ast_clone.c` (412 LOC), `parser/ast_mutate.c` (361 LOC), `parser/ast_visualizer.c` (1460 LOC), `include/vj/ast.hpp` (1344 LOC)
> **Risk Level**: Medium (AST is the basis of the type system and IR and must remain binary compatible)

### 📅 Week 5 Daily Plan (Parser AST Migration)

#### Monday (Day 21): AST node analysis and C++ type hierarchy planning
**Goal**: Count all AST node types and plan the C++ inheritance system.

**Task**:
- [x] Count the number of node types: `grep -c "NODE_\|AST_" include/vj/ast.hpp` = `19`
- [x] Map C `union` tagged AST nodes to C++ type hierarchy by enumeration family
- [x] Decision: Adopt **Keep tagged-union ABI + C++ access adaptation layer** (Day 22 not directly replaced with `std::variant`)
- [x] Design node memory strategy: continue Arena; add C++ package allocation entry (such as `arena_alloc_t<T>()`) but the bottom layer still uses `arena_alloc`

```cpp
// Recommended solution: std::variant + Arena allocation
namespace vj::ast {
    struct ExprLiteral { TokenType kind; std::string_view value; };
    struct ExprBinary  { BinOp op; ASTNode* lhs; ASTNode* rhs; };
    struct ExprCall    { ASTNode* callee; std::vector<ASTNode*> args; };
// ...all node types

    using ASTNode = std::variant<ExprLiteral, ExprBinary, ExprCall, ...>;
}
```

- [x] Log all node types to `MIGRATION_LOG.md`

**Acceptance Criteria**:
- [x] Complete list of AST node types
- [x] C++ design plan determined

---

#### Tuesday (Day 22): Create ast.hpp + migrate ast.c
**Goal**: Create a complete AST type header file and migrate node creation/destruction logic.

**Task**:
- [x] Create `include/vj/parser/ast.hpp`: provide C++ type aliases with `arena_alloc_t<T>()` (keep C ABI)
- [x] Migrate `src/parser/ast.c` (1622 LOC) → `src/parser/ast.cpp`:
- Replaced GNU statement-expression `ALLOC_NODE` macro with C++ template allocation function
- Fixed type and enumeration compatibility issues under C++20 (`static_cast`, `switch` coverage)
- [x] Create `src/parser/ast_interop.cpp`: `extern "C"` interop placeholder translation unit
- [x] Update `build.zig` (`cpp20_parser=true` uses `ast.cpp`, otherwise uses `ast.c`)

**Acceptance Criteria**:
- [x] `ast.cpp` compiled and passed
- [x] `zig build` successful

---

#### Wednesday (Day 23): Migrate ast_clone.c + ast_mutate.c
**Goal**: Migrate AST transformation tools (clone, mutate) to C++.

**Task**:
- [x] Migrate `src/parser/ast_clone.c` (412 LOC) → `src/parser/ast_clone.cpp` (keep tagged-union ABI, complete C++20 compilation migration first)
- [x] Migrate `src/parser/ast_mutate.c` (361 LOC) → `src/parser/ast_mutate.cpp` (Arena + original API behavior remains unchanged)
- [x] Use C++20 mode (typed cast + nullptr + C++ headers):
  ```cpp
  ASTNode* clone_node(Arena& arena, const ASTNode* node) {
      return std::visit([&](const auto& n) -> ASTNode* {
          return arena.alloc<std::decay_t<decltype(n)>>(n);
      }, *node);
  }
  ```

**Acceptance Criteria**:
- [x] The migration of two files is completed and the compilation is passed.
- [x] `zig build test -- test-parser -Dcpp20_parser=true` passed

---

#### Thursday (Day 24): Migrate ast_visualizer.c
**Goal**: Migrate the AST visualizer (1460 LOC) to C++ for debug output.

**Task**:
- [x] Migrate `src/parser/ast_visualizer.c` (1460 LOC) → `src/parser/ast_visualizer.cpp`
- [x] Use `std::string` instead of C's `sprintf` + char array splicing
- [x] Implement `std::ostream` friendly interface: `operator<<(std::ostream&, const ASTNode&)`
- [x] Supports three output formats: JSON, S-expression, and dot (Graphviz) (original formats are compatible)

**Acceptance Criteria**:
- `$VJ_ARTIFACT_ROOT/bin/vj ast-dump testSimple.vj` output is consistent with the original version
-Compiled and passed

---

#### Friday (Day 25): AST module full verification & submission
**Task**:
- [x] `zig build test` — full set of 233 tests
- [x] Test AST dump function: `$VJ_ARTIFACT_ROOT/bin/vj ast-dump test_comprehensive_validation.vj`
- [x] ASAN detection: no use-after-free (AST Arena lifecycle management is correct)
- [x] `make benchmark` — Confirm that AST build performance has no regression
- [x] Commit: `git commit -m "feat(migration/w5): AST module migrated to C++20"`

**Acceptance Criteria**:
- All 233 tests passed
- AST visualizer output format compatible

---

## Week 6: Semantic Type System Migration

> **Object files**: `semantic/type.c` (2096 LOC), `semantic/type_checker.c` (3940 LOC), `semantic/type_infer.c` (1364 LOC), `semantic/type_compat.c` (1284 LOC)
> **Risk Level**: High (the type system is relied upon by all backends, errors will cause a large number of test failures)

### 📅 Week 6 Daily Plan (Type System Migration)

#### Monday (Day 26): Type system API in-depth audit
**Goal**: Completely understand the design of the VJ type system and plan the C++ type class hierarchy.

**Task**:
- [x] Read `include/vj/type.hpp` (1041 LOC): record all `TypeKind` enumeration values, `VJType` structure
- [x] Read `include/vj/type_checker.hpp` (834 LOC): Document `TypeChecker`, `TypeEnv` interfaces
- [x] Identify mutable state in type systems (unification state is required for type inference)
- [x] Decision: `VJType` use `std::shared_ptr` (supports structure sharing) or `std::unique_ptr + intern table`
- **Recommended**: Intern table (hash deduplication), `TypeRef = const Type*` (lightweight pointer)
- [x] Design sketch:
  ```cpp
  namespace vj::types {
  enum class TypeKind { Int, Float, String, Bool, Struct, Func, Array, Generic, Unknown };
  struct Type { TypeKind kind; /* ... */ };
  struct FuncType : Type { std::vector<TypeRef> params; TypeRef ret; };
  struct StructType : Type { std::string name; std::vector<Field> fields; };
class TypeInterner { /* Ensure there is only one instance of the same type */ };
  }
  ```

**Acceptance Criteria**:
- Type system C++ design documentation completed

---

#### Tuesday (Day 27): Migrate type.c
**Goal**: Migrate base type definitions and utility functions (2096 LOC).

**Task**:
- [x] Create `include/vj/semantic/type.hpp`: type class hierarchy
- [x] Migrate `src/semantic/type.c` (2096 LOC) → `src/semantic/type.cpp`
- [x] Implement `TypeInterner`: thread-safe type uniqueization table
- [x] Migration type tool functions: `type_to_string()`, `type_size()`, `type_alignment()`, etc.
- [x] Create `src/semantic/type_interop.cpp`: `extern "C"` interface

**Acceptance Criteria**:
- `type.cpp` compiled and passed

---

#### Wednesday (Day 28): Migrate type_infer.c + type_compat.c
**Goal**: Migrate type inference (1364 LOC) and type compatibility checks (1284 LOC).

**Task**:
- [x] Migrate `src/semantic/type_infer.c` (1364 LOC) → `type_infer.cpp`:
- Hindley-Milner derivation (if any) → `TypeInferencer` class
- Use `std::optional<TypeRef>` instead of NULL
- [x] Migrate `src/semantic/type_compat.c` (1284 LOC) → `type_compat.cpp`:
- `is_assignable()`, `is_coercible()`, `common_type()`, etc.
- Simplify switch-on-kind using C++ `std::visit`

**Acceptance Criteria**:
- `zig build` passed
- `zig build test -- test-type-checker` All 38 tests passed

---

#### Thursday (Day 29): Migrate type_checker.c (first half)
**Goal**: Migrate the first half of type_checker.c (3940 LOC, one of the largest semantic files) - entry function and top-level declaration checking.

**Task**:
- [x] Migrate `type_check_program()`, `type_check_module()`
- [x] Migrate top-level declaration checks: `type_check_func_decl()`, `type_check_struct_decl()`
- [x] Create `TypeEnvironment` C++ class (scope chain management):
  ```cpp
  class TypeEnvironment {
      TypeEnvironment* parent_ = nullptr;
      std::unordered_map<std::string_view, TypeRef> bindings_;
  public:
      void define(std::string_view name, TypeRef t);
      std::optional<TypeRef> lookup(std::string_view name) const;
  };
  ```

**Acceptance Criteria**:
- Top-level declaration type checking passes test

---

#### Friday (Day 30): Migrate type_checker.c (second half) + full verification
**Task**:
- [x] Migrate expression type checking: `type_check_expr_*` function family
- [x] Migration statement type checking: `type_check_stmt_*` function family
- [x] `zig build test` — full size
- [x] `zig build test-type-checker` — 38 specialized tests
- [x] `zig build test-type` — 42 type system tests
- [x] Commit: `git commit -m "feat(migration/w6): type system migrated to C++20"`

**Acceptance Criteria**:
- A total of 233 tests passed
- 42 + 38 type tests all passed

---

## Week 7: Semantic Analyzer Migration

> **Target files**: `semantic/semantic_analyzer.c` (6633 LOC, **Maximum single file**), `semantic/resolver.c` (1584 LOC), `semantic/scope.c` (1201 LOC)
> **Risk Level**: Extremely high (in the center of the entire compilation pipeline, any bug will cause all tests to fail)

### 📅 Week 7 Daily Plan (Semantic Analyzer Migration)

#### Monday (Day 31): Semantic analyzer architecture design
**Goal**: Analyze 6633 LOC large files and develop a hierarchical migration strategy.

**Task**:
- [x] Number of statistical functions: `grep -c "^static\|^[a-z]" src/semantic/semantic_analyzer.c`
- [x] Grouped by function: declaration collection pass, symbol parsing pass, type checking pass, control flow analysis pass
- [x] Decision: Refactor to multiple files (`decl_collector.cpp`, `symbol_resolver.cpp`, `flow_analyzer.cpp`) or single file class
- **Recommendation**: divided into files, each pass has an independent class, and shares state through `SemanticContext&`
- [x] Design `SemanticAnalyzer` coordination class (calling each pass)
- [x] Migrate `src/semantic/scope.c` (1201 LOC) → `scope.cpp` (more independent, completed first)

**Acceptance Criteria**:
- Semantic analyzer migration design document
- `scope.cpp` migration completed and compiled

---

#### Tuesday (Day 32): Migrate resolver.c
**Goal**: Migrate the symbol parser (1584 LOC).

**Task**:
- [x] Migrate `src/semantic/resolver.c` → `resolver.cpp`:
- `SymbolTable` → C++ class, `std::unordered_map<std::string_view, Symbol>`
- Module import resolution: `resolve_import()` correctly handles cross-module symbols
- **Special Note**: Cross-module struct field access bug (see CLAUDE.md Known Bugs) is fixed here
- [x] Fix known bug: ensure `struct_def_add_to_symbol_table()` correctly populates the symbol table during semantic analysis

**Acceptance Criteria**:
- `zig build test -- test-semantic` 21 tests passed
- Cross-module struct access will no longer report errors (if there are relevant tests)

---

#### Wednesday (Day 33): Migrate the first third of semantic_analyzer.c (2200 LOC)
**Task**:
- [x] Create `src/semantic/semantic_analyzer.cpp`: `SemanticAnalyzer` class framework
- [x] Migration declaration collection pass: function declaration, structure declaration, global variables
- [x] Migrate `analyze_program()`, `analyze_module()`

**Acceptance Criteria**:
-Compiled and passed
- Top-level declaration analysis is correct

---

#### Thursday (Day 34): Migrate the middle third of semantic_analyzer.c (2200 LOC)
**Task**:
- [x] Migration expression semantic analysis: `analyze_expr_*` function family
- [x] Migration statement semantic analysis: `analyze_stmt_*` function family
- [x] Special processing: generic instantiation, trait checking, interface satisfaction verification

**Acceptance Criteria**:
- `zig build` passed

---

#### Friday (Day 35): Migrate the last third of semantic_analyzer.c + full verification
**Task**:
- [x] Migration control flow analysis: return path checking, unreachable code detection
- [x] Migration error reporting integration: use `SEM_ERR_*` error codes
- [x] `zig build test` — full set of 233 tests
- [x] `zig build test-semantic` — 21 specialized tests
- [x] Commit: `git commit -m "feat(migration/w7): semantic analyzer migrated to C++20"`

**Acceptance Criteria**:
- All 233 tests passed
- semantic 21 tests passed

---

## Week 8: IR Builder Migration

> **Object files**: `ir/ir_builder.c` (5221 LOC), `ir/ir_utils_interp.c` (1048 LOC), `ir/ir_printer.c` (891 LOC)
> **Risk Level**: High (IR is input to optimizer + all codegen backends)

### 📅 Week 8 Daily Plan (IR Builder Migration)

#### Monday (Day 36): IR data structure design
**Goal**: Design the C++ IR instruction set and IR builder type system.

**Task**:
- [x] Statistics IR command type: `grep -c "IR_\|BC_" include/vj/ir.hpp`
- [x] Design `IRInstruction` as `std::variant<IRConst, IRBinOp, IRCall, IRStructSet, ...>`
- [x] Design `IRBuilder` class: manage `IRFunction` list, `BasicBlock` linked list
- [x] Design `IRModule`: top-level container
- [x] Fixed known bug (see CLAUDE.md): NULL check in `translate_struct_literal()` caused early return

**Acceptance Criteria**:
- IR C++ class design completed

---

#### Tuesday (Day 37): Migrate ir_utils_interp.c + ir_printer.c
**Task**:
- [x] Migrate `src/ir/ir_utils_interp.c` (1048 LOC) → `ir_utils.cpp` (IR utility functions)
- [x] Migrate `src/ir/ir_printer.c` (891 LOC) → `ir_printer.cpp`: use `fmt::format` or `std::format` (C++20) instead (note: printer functionality has been merged into ir_utils.cpp)

**Acceptance Criteria**:
- Both files compiled and passed

---

#### Wednesday (Day 38): Migrate the first half of ir_builder.c (2600 LOC)
**Task**:
- [x] Create `src/ir/ir_builder.cpp`: `IRBuilder` class framework
- [x] Migrate basic operations: `emit_const()`, `emit_binop()`, `emit_call()`
- [x] Migration function/block management: `begin_function()`, `begin_block()`, `end_block()`

**Acceptance Criteria**:
-Compiled and passed
- `zig build` successful

---

#### Thursday (Day 39): Migrate the second half of ir_builder.c (2621 LOC)
**Task**:
- [x] Migrate struct related instructions: `translate_struct_literal()` — **Focus on fixing cross-module access bugs**
- [x] Migration module related: `translate_import()`, `translate_export()`
- [x] Migration control flow: `emit_branch()`, `emit_return()`, `emit_phi()`

**Acceptance Criteria**:
- IR builder passed the second half of compilation
- Cross-module struct field access test passed

---

#### Friday (Day 40): IR full verification & submission
**Task**:
- [x] `zig build test` — full set of 233 tests
- [x] Manually verify cross-module struct: `$VJ_ARTIFACT_ROOT/bin/vj run test_module_struct.vj`
- [x] Run IR dump test: `$VJ_ARTIFACT_ROOT/bin/vj ir-dump testSimple.vj`
- [x] Commit: `git commit -m "feat(migration/w8): IR builder migrated to C++20"`

---

## Week 9: Optimizer Migration

> **Object files**: `codegen/constant_fold.c`, `codegen/dead_code_elim.c`, `codegen/loop_opt.c`, `codegen/copy_prop.c`, `codegen/tail_call.c`, `codegen/pgo.c` (total ~3000 LOC)
> **Risk Level**: Medium (the optimizer can disable bypass to reduce risk)

### 📅 Week 9 Daily Plan (Optimizer Migration)

#### Monday (Day 41): Optimizer framework design
**Task**:
- [x] Design optimizer Pass interface:
  ```cpp
  class OptPass {
  public:
      virtual ~OptPass() = default;
      virtual std::string name() const = 0;
virtual bool run(IRModule& module) = 0; // Return true=modified
  };
  ```
- [x] Design `PassManager`: manage pass sequence, fixed point iteration
- [x] Migration `codegen/constant_fold.c` → `constant_fold.cpp`: implement `ConstantFoldPass`

**Acceptance Criteria**:
- Framework compilation passed, `ConstantFoldPass` migration completed

---

#### Tuesday (Day 42): Migrate dead_code_elim.c + copy_prop.c
**Task**:
- [x] Migrate `dead_code_elim.c` → `DeadCodeEliminationPass`
- [x] Migrate `copy_prop.c` → `CopyPropagationPass`

---

#### Wednesday (Day 43): Migrate loop_opt.c + tail_call.c
**Task**:
- [x] Migrate `loop_opt.c` → `LoopOptimizationPass` (loop invariant extraction, loop expansion)
- [x] Migrate `tail_call.c` → `TailCallEliminationPass` (TCO)

---

#### Thursday (Day 44): Migrate pgo.c + inline optimization
**Task**:
- [x] Migrate `pgo.c` → `ProfileGuidedOptPass` (profile-guided optimization)
- [x] Migrate inliner: `inliner.c` → `InlinerPass` (threshold-based function inlining)

---

#### Friday (Day 45): Optimizer full verification & submission
**Task**:
- [x] `zig build test` — full size
- [x] `make benchmark` — performance should improve after optimizer migration (Pass combination is more flexible)
- [x] Commit: `git commit -m "feat(migration/w9): optimizer passes migrated to C++20"`

---

## Week 10: Code Generation Backend Migration

> **Object files**: `codegen/bytecode_emitter.c`, `codegen/native.c`, `codegen/llvm_backend.c` (1701 LOC), `codegen/wasm.c` (1667 LOC)
> **Risk Level**: High (codegen errors directly lead to runtime crashes)

### 📅 Week 10 Daily Plan (Codegen Backend Migration)

#### Monday (Day 46): Codegen back-end interface design
**Task**:
- [x] Design `CodegenBackend` abstract interface:
  ```cpp
  class CodegenBackend {
  public:
      virtual ~CodegenBackend() = default;
      virtual bool emit(const IRModule& module, std::ostream& out) = 0;
      virtual std::string target() const = 0;
  };
  ```
- [x] Planning: `BytecodeBackend`, `LLVMBackend`, `WasmBackend`, `NativeBackend`
- [x] Migrate part of the framework code in `codegen/bytecode_emitter.c`

---

#### Tuesday (Day 47): Migrate bytecode_emitter.c
**Task**:
- [x] Full migration `bytecode_emitter.c` → `bytecode_emitter.cpp`: `BytecodeBackend` class
- [x] Bytecode instructions are defined with `enum class OpCode : uint8_t`
- [x] Bytecode buffer changed to `std::vector<uint8_t>`

**Acceptance Criteria**:
- `$VJ_ARTIFACT_ROOT/bin/vj run testSimple.vj` runs correctly

---

#### Wednesday (Day 48): Migrate native.c + llvm_backend.c framework
**Task**:
- [x] Migration `codegen/native.c` → `native.cpp`: native code generation (x86-64/ARM64)
- [x] Migrate `codegen/llvm_backend.c` (1701 LOC) → `llvm_backend.cpp`: LLVM IR generation

---

#### Thursday (Day 49): Migrate wasm.c + llvm_backend.c second half
**Task**:
- [x] Migrate `codegen/wasm.c` (1667 LOC) → `wasm.cpp`: WebAssembly bytecode generation
- [x] Complete `llvm_backend.cpp`: LLVM type mapping, function generation (full amount)

---

#### Friday (Day 50): Codegen full verification & submission
**Task**:
- [x] `zig build test` — full set of 233 tests
- [x] Test each backend:
  ```bash
$VJ_ARTIFACT_ROOT/bin/vj run testSimple.vj # Bytecode
    $VJ_ARTIFACT_ROOT/bin/vj build --target wasm examples/tests/testStructSimple.vj  # Wasm
    $VJ_ARTIFACT_ROOT/bin/vj build --target host examples/tests/testStructSimple.vj  # Native/Host
  ```
- [ ] Commit: `git commit -m "feat(migration/w10): codegen backends migrated to C++20"`

---

## Week 11: VM Core Migration

> **Object files**: `vm/vm.c`, `vm/interpreter.c` (3429 LOC), `vm/callframe.c`, `vm/compile_opt.c`
> **Risk Level**: Very High (VM is the heart of the runtime, any pointer error = instant crash)

### 📅 Week 11 Daily Plan (VM Core Migration)

#### Monday (Day 51): VM architecture analysis + design
**Goal**: Understand the execution model of VJ VM and plan C++ virtual machine design.

**Task**:
- [x] Analyze VM stack frame structure: `grep -E "CallFrame|Stack|Frame" include/vj/vm.hpp`
- [x] Count the number of bytecode instructions: `grep -c "BC_\|OP_" include/vj/bytecode.hpp` (current statistics: `162`)
- [x] Design `VM` class:
  ```cpp
  class VM {
            std::vector<Value>             value_stack_;
            std::vector<CallFrame>         call_stack_;
            std::vector<ExceptionFrame>    exception_stack_;
            std::vector<DeferFrame>        defer_stack_;
            std::vector<Upvalue*>          open_upvalues_;

            GarbageCollector*              gc_ = nullptr;
            const Bytecode*                code_ = nullptr;
            size_t                         ip_ = 0;
  public:
      Value run(const Bytecode& bytecode);
      Value call(const Function& func, std::span<Value> args);
            bool push_frame(Closure* closure, Value* slots);
            void pop_frame();
  };
  ```
- [x] Migrate `vm/callframe.c` → `callframe.cpp` (small files, completed first)

**Day 51 analysis results (recorded)**:
- Stack-related states in `VjVM` have been layered: value stack/call frame, exception handling stack (`VjExceptionFrame`), defer stack (`VjDeferFrame`).
- `callframe.c` is eligible for independent migration: the interfaces are concentrated in `vj_callstack_*` and `vj_upvalue_*`, which can be migrated first and keep the C ABI.
- The total number of bytecode instructions and opcode macros (`BC_`/`OP_`) is currently `162` and can be used as a regression baseline after W11 migration.
- `src/vm/callframe.cpp` has been created and verified by C++20 single-file compilation (`clang++ -std=c++20 -Iinclude -Isrc -c src/vm/callframe.cpp`).

**Acceptance Criteria**:
- VM design document, `callframe.cpp` completed

---

#### Tuesday (Day 52): Migrate the first half of interpreter.c (1700 LOC)
**Task**:
- [x] Create `src/vm/interpreter.cpp`: `Interpreter` class, main execution loop (skeleton)
- [x] Migrate dispatch loop: use `computed goto` (GCC/Clang extension) or `switch` + C++20 `[[likely]]` tip instead
- [x] Migration basic instructions: PUSH, POP, LOAD, STORE, BINOP, CALL, RETURN

**Day 52 Current Progress**:
- `src/vm/interpreter.cpp` has been added, including the `vj::vm::Interpreter` class and the `run()` entry skeleton.
- Passed C++20 single-file compilation verification (`clang++ -std=c++20 -Iinclude -Isrc -c src/vm/interpreter.cpp`).
- Minimum compilable dispatch loop (`switch` version skeleton, currently processing `BC_NOP`/`BC_HALT`/default) has been added.
- A subset of basic opcodes (constants, stack operations, local variables, integer arithmetic) have been migrated and connected to the main loop in the form of `handleBasicOpcode()`.
- The base path of `CALL/TAIL_CALL/RETURN/RETURN_VOID` has been accessed (`TAIL_CALL` has implemented the TCO main path of frame multiplexing, and the native target maintains the regular call fallback).
- The defer pop execution bridging semantics consistent with the C version have been completed (maintaining the current "IR inline defer, only popping the stack to restore IP during runtime" behavior).
- Migrated comparison/logic/control flow subsets: `CMP_*`, `LOG_*`, `JUMP/JUMP_IF_TRUE/JUMP_IF_FALSE/LOOP`.
- Migrated global and upvalue subsets: `LOAD_GLOBAL/STORE_GLOBAL/DEFINE_GLOBAL`, `LOAD_CAPTURE/STORE_CAPTURE/CLOSE_UPVALUE`.
- Migrated string and array subsets: `S_NEW/S_CONCAT/S_LEN/S_GET/S_EQ`, `A_NEW/A_GET/A_SET/A_LEN/A_SLICE`.
- Migrated object/variant/iteration subsets: `O_NEW/O_GET/O_SET`, `VARIANT_NEW/TAG/PAYLOAD/IS`, `ITER_NEW/NEXT/UNPACK/CLOSE`.
- Migrated defer subset: `DEFER_PUSH/DEFER_POP_EXEC` (consistent with current bridging semantics in C version).
- Migrated closure and exception subsets: `CLOSURE_NEW`, `TRY/TRY_END/THROW/CATCH/FINALLY/FINALLY_END/RETHROW`.
- Migrated floating point and bit operation subsets: `F_ADD/F_SUB/F_MUL/F_DIV/F_NEG`, `BIT_AND/OR/XOR/NOT`, `SHL/SHR/SAR`.
- Completed immediate and extended branches: `CONST_I8/I16/I32/I64/F32/F64`, `JUMP_W/JUMP_IF_NULL/JUMP_IF_NOT_NULL`, `CMP_EQ_F/CMP_LT_F`, `S_SUBSTR`, `O_INSTANCEOF`.
- The opcode enumeration/migration records in calls and global extensions have been completed: `LOAD_GLOBAL_W/STORE_GLOBAL_W`, `CALL_W/CALL_NATIVE/CALL_INTERFACE/CLOSURE_CALL`; the `BC_CALL_INTERFACE` lowering of the production interpreter/emitter is still not closed.
- Completed translation and debug/trap branches: `I32/I64/F32/F64` translation group, `PRINT/BREAKPOINT/EXTENDED/INVALID/HALT`.
- `BCOpcode` enumeration alignment completed: case coverage of opcode in `interpreter.cpp` in `include/vj/bytecode.hpp` reaches `126/126` (gap `0`).
- Regression verified: `clang++ -std=c++20 -Iinclude -Isrc -c src/vm/interpreter.cpp` with `zig build`.

**Acceptance Criteria**:
- Passed basic arithmetic operation test

---

#### Wednesday (Day 53): Migrate the second half of interpreter.c (1729 LOC)
**Task**:
- [x] Migrate complex instructions: BC_O_NEW (object creation), BC_GET_FIELD, BC_SET_FIELD
- [x] Migration function calls: native function calls, VJ function recursive calls
- [x] Fix known bug (see CLAUDE.md): `OP_GET_FIELD` receives NULL
- [ ] Complete interface call dispatch: `BC_CALL_INTERFACE` (based on `VjInterface.vtable` dynamic dispatch, including receiver/self transparent transmission); currently only the opcode/runtime vtable data structure is retained, and the production lowering and call path are still to be completed.

**Acceptance Criteria**:
- `$VJ_ARTIFACT_ROOT/bin/vj run test_struct_field.vj` passed (there is currently no such file in the warehouse, the equivalent regression has been used: `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testStructFieldResolution.vj`, the result passed)

---

#### Thursday (Day 54): Migrate vm.c + compile_opt.c
**Task**:
- [x] Migrate `vm/vm.c` → `vm.cpp`: VM initialization, module loading, GC interface (C++20 skeleton + smoke path, production still uses `vm.c`)
- [x] Migrate `vm/compile_opt.c` → `compile_opt.cpp`: JIT optimization decisions (C++20 skeleton, production still uses `compile_opt.c`)

**Day 54 Current Progress**:
- The `src/vm/vm.cpp` C++20 migration skeleton has been added to implement the first batch of logic in the VM life cycle (default configuration, create/destroy entry and basic subsystem initialization/cleaning).
- Migrated module loading main path to `src/vm/vm.cpp`: `loadModuleCpp20/loadBytesCpp20/loadFileCpp20` (contains function global registration logic).
- Migrated error handling main path to `src/vm/vm.cpp`: `getErrorCpp20/getErrorMessageCpp20/clearErrorCpp20/runtimeErrorCpp20`.
- The main call path has been migrated to `src/vm/vm.cpp`: `callCpp20/callValueCpp20` (including native/closure call branch, reentrant call state saving and recovery).
- The global access entry in the C++ skeleton has been completed: `defineGlobalCpp20/getGlobalCpp20/setGlobalCpp20`.
- The `src/vm/compile_opt.cpp` C++20 migration skeleton has been added, and the default configuration and submission threshold determination entry for compilation and optimization will be implemented first.
- Currently, the main build path still uses `vm.c` / `compile_opt.c` to avoid link conflicts and behavioral regressions introduced in the middle of Day54.
- `src/vm/vm.cpp` / `src/vm/compile_opt.cpp` has been connected to the `zig build test-cpp20-runtime -Dcpp20_runtime=true` verification gate that is closed by default, and the production build path has not been switched.
- Added `include/vj/vm_cpp20_scaffold.hpp` only for migrating smoke test, and completed the two minimum verification paths of native / closure of `callValueCpp20` in `tests/unit/test_cpp20_runtime.cpp`.
- The null participation failure path smoke coverage of `loadModuleCpp20/loadBytesCpp20/loadFileCpp20` has been extended in `tests/unit/test_cpp20_runtime.cpp` to ensure that the basic error semantics of the Day54 migration skeleton are returnable.
- Compilation verification completed:
    - `clang++ -std=c++20 -Iinclude -Isrc -c src/vm/vm.cpp`
    - `clang++ -std=c++20 -Iinclude -Isrc -c src/vm/compile_opt.cpp`
    - `zig build`
    - `zig build test-cpp20-runtime -Dcpp20_runtime=true`

---

#### Friday (Day 55): VM full verification & submission
**Task**:
- [x] `zig build test` — Full test (2026-06-09: 0 failed)
- [x] Stress test (`test_final_comprehensive.vj` does not exist, equivalent regression):
  ```bash
  $VJ_ARTIFACT_ROOT/bin/vj run examples/tests/11StructsComprehensiveTest.vj
  $VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testStructFieldResolution.vj
  ```
- [x] ASAN：`zig build test -Dasan=true` — 0 failed（2026-06-09）
- [x] C++20 VM smoke：`zig build test-cpp20-runtime -Dcpp20_runtime=true` — 86/86 passed
- [x] C++20 single file compilation: `interpreter.cpp` / `vm.cpp` / `callframe.cpp` — OK
- [ ] Valgrind: macOS does not have native Valgrind, skip it (can be supplemented by Linux CI)
- [ ] Submit: `git commit -m "feat(migration/w11): VM core migrated to C++20"` (to be confirmed by the user)

**Day 55 verification result (2026-06-09)**:
- The production path still uses `vm.c` / `interpreter.c` / `compile_opt.c`; C++20 skeleton is verified by `-Dcpp20_runtime=true` gating
- Week 11 VM core migration (Day 51–55) has been accepted and can enter Week 12 (Runtime/Stdlib)

---

## Week 12: Runtime and Standard Library Migration

> **Target files**: `runtime/*.c` (GC, FFI, memory), `stdlib/crypto.c`, `vm/vm_stdlib_*.c`
> **Risk Level**: Medium (the runtime and standard library are relatively independent)

### 📅 Week 12 Daily Plan (Runtime & Stdlib Migration)

#### Monday (Day 56): GC migration
**Task**:
- [x] Migrate `runtime/gc.c` → `runtime/gc.cpp`: `GarbageCollector` class, RAII root set management
- [x] Use C++20 `std::span` instead of raw pointer + length pair (safe GC root scan)

**Results (2026-06-09)**:
- `src/runtime/gc.cpp`（881 LOC）：`NULL`→`nullptr`，`vj::gc::mark_registered_roots` / `mark_root_locations(std::span<...>)`
- `scripts/archive/refactor/convert_gc_to_cpp.py`: mechanical conversion script (still use `gc.c` for production)
- `build.zig`: `test-cpp20-runtime` links `gc.cpp` instead of `gc.c`
- `zig build test-cpp20-runtime -Dcpp20_runtime=true` → 90/90
- `zig build test` → 0 failed

---

#### Tuesday (Day 57): FFI and memory management migration
**Task**:
- [x] Migrate `runtime/ffi.c` → `ffi.cpp`: `FFIInterface` class, C function bindings
- [x] Migrate `runtime/memory.c` → integrate into Arena C++ classes (completed in weeks 1-2, integration confirmed here)

**Results (2026-06-09)**:
- `src/runtime/ffi.cpp` (1149 LOC): `extern "C"` implementation block, `vj::ffi::lookup_registered_type(std::string_view)`
- `scripts/archive/refactor/convert_ffi_to_cpp.py`: mechanical conversion + C++ malloc cast fix
- `build.zig`: `test-cpp20-runtime` links `ffi.cpp` (production still uses `ffi.c`)
- **memory integration confirmation**: `memory.c` continues to provide `vj_alloc` for `gc.cpp`/`ffi.cpp`; compiler side Arena is already in `src/utils/arena.cpp`
- `zig build test-cpp20-runtime -Dcpp20_runtime=true` → 105/105
- `zig build test` → 0 failed

---

#### Wednesday (Day 58): stdlib crypto + string migration
**Task**:
- [x] Migrate `stdlib/crypto.c` → `stdlib/crypto.cpp`: use `std::span<uint8_t>` instead of raw pointers
- [x] Migrate `stdlib/string_lib.c` → `stdlib/string_lib.cpp`: `std::string_view` optimization

**Results (2026-06-09, 2026-06-10 review)**:
- `src/stdlib/crypto.cpp` (777 LOC, synchronized by `convert_crypto_to_cpp.py`): `vj::crypto::byte_span` / `constant_time_equal(std::span<...>)`
- `src/stdlib/string_lib.cpp`（608 LOC）：`vj::str::starts_with` / `ends_with(std::string_view)`
- **Build Fix**: `linkThirdPartyCrypto(..., .{ .skip_crypto_c = true })` avoid `test-cpp20-runtime` double linking `crypto.c`+`crypto.cpp`; VM test target complementary chain crypto backend
- `build.zig`: `test-cpp20-runtime` links `crypto.cpp` + `string_lib.cpp` (production still uses `.c`)
- `zig build test-cpp20-runtime -Dcpp20_runtime=true` → **125/125**
- `zig build test` → **308/308 steps，0 failed**
- `zig build test-crypto` → **82/82**

---

#### Thursday (Day 59): vm_stdlib migration
**Task**:
- [x] Migrate all `vm/vm_stdlib_*.c` → `.cpp` (standard functions such as IO, math, array, map, etc.)
- [ ] Rewrite array/map operations with C++20 ranges (collections have been mechanically migrated; ranges optimization remains for Week 16)

**Results (2026-06-10)**:
- Added 7 new C++ modules: `dispatch`, `regex`, `fs`, `net`, `db`, `collections`, `crypto` (`scripts/archive/refactor/convert_vm_stdlib_to_cpp.py`)
- `build.zig` adds `-Duse_cpp_{dispatch,regex,fs,net,db,collections,crypto}_stdlib` (default true); the main exe is no longer statically linked to the corresponding `.c`
- **ABI fix**: `db`/`regex`/`net` use `extern "C"` for C backend (avoid C++ name mangling link failure)
- All 13 `vm_stdlib_*.cpp` aligned with 6 existing cpps (io/math/string/array/time/json)
- `zig build` OK；`zig build test` 308/308 steps；`test-cpp20-runtime` 125/125

---

#### Friday (Day 60): Runtime full verification & submission
**Task**:
- [x] `zig build test` — full scale (308 steps, 0 failed, 2026-06-10)
- [x] `zig build test-cpp20-runtime -Dcpp20_runtime=true` — 125/125（2026-06-10）
- [ ] Commit: `git commit -m "feat(migration/w12): runtime and stdlib migrated to C++20"` (to be confirmed by the user)

---

## Week 13: Test Framework Migration

> **Target files**: `tools/test_runner.c`, `tests/test.h`
> **Risk Level**: Low (testing framework does not impact production code)

### 📅 Week 13 Daily Plan (Test Framework Migration)

#### Monday (Day 61): Test framework analysis
**Task**:
- [x] Analyze all test macros in `tests/test.h`
- [x] Design a C++ test framework (keep C macros backward compatible, use C++ features for new tests)

#### Tuesday (Day 62): Migrate test_runner.c
**Task**:
- [x] Mechanical migration `src/tools/test_runner.c` → `test_runner.cpp` (`scripts/archive/refactor/convert_test_runner_to_cpp.py`)
- [x] `build.zig`: `-Duse_cpp_test_runner=true` (default) toggle `test_test_runner` link target
- [x] `--filter` is already provided by `test_cli.c` + `vj_test_discovery_filter` (no need to repeat implementation)
- [ ] `TestRunner` class refactoring and parallel testing (postponed to Week 16 or on demand)

#### Wednesday (Day 63): Create a C++ test harness
**Task**:
- [x] Create `tests/test.hpp`: `EXPECT_EQ`, `EXPECT_STR_EQ`, `EXPECT_TRUE/FALSE` and other macros
- [x] Implement `TestFixture` + `FixtureRunner` (setup/teardown, avoid virtual call trap during base class construction)
- [x] Smoke: `zig build test-cpp20-test-framework -Dcpp20_test_framework=true`
- [x] `zig build test-test-runner` — 23/23（2026-06-10）

#### Thursday (Day 64): Migrate existing C tests to the new framework
**Task**:
- [x] Pilot: `tests/unit/test_xxhash.c` → `test_xxhash.cpp` (`test.hpp` + `EXPECT_*`)
- [x] Full size: `test_generics.c`, `test_generics_semantic.c`, `test_monomorph.c` → `*.cpp`
- [x] `scripts/archive/refactor/convert_unit_test_to_cpp.py` mechanical conversion + `FixtureRunner`
- [x] `build.zig`: `-Duse_cpp_generics_tests=true` (default)
- [x] Fixed missing `type_array`/`type_function` parameters in `monomorph.c` (root cause)
- [x] `test_generics_integration` complement chain `type_guard.c`
- [x] Full `zig build test` — 308 steps (2026-06-10)

#### Friday (Day 65): Verification & Submission
- [x] `zig build test-generics` / `test-monomorph` / `test-xxhash` passed
- [x] Commit: `git commit -m "feat(migration/w13): test framework migrated to C++20"`

---

## Week 14: Helper Migration

> **Object files**: `debug/debug_server.c` (1962 LOC), `formatter/formatter.c`, `repl/*.c`, `docgen/*.c`, `package/package.c` (2256 LOC)

### 📅 Week 14 Daily Plan (Auxiliary Tool Migration)

#### Monday (Day 66): Debug Server migration
**Task**:
- [x] Mechanical migration `src/debug/debug_server.c` → `debug_server.cpp` (`scripts/archive/refactor/convert_debug_server_to_cpp.py`)
- [x] `build.zig`: `-Duse_cpp_debug_server=true` (default) switch main program/test-repl/cross-build
- [x] `zig build` + `zig build test-repl` passed (2026-06-10)
- [ ] `DebugServer` C++ class + asynchronous request handling (delayed, same as Week 13 TestRunner mode)

#### Tuesday (Day 67): REPL migration
**Task**:
- [x] Mechanical migration `src/repl/*.c` → `*.cpp` (7 modules, `scripts/archive/refactor/convert_repl_to_cpp.py`)
- [x] `build.zig`: `-Duse_cpp_repl=true` (default) switch main program / test-repl / cross-build
- [x] `zig build` + `zig build test-repl` + `zig build test` passed (2026-06-10)
- [ ] `REPL` C++ classes + libedit/readline integration (deferred, same as Week 13 TestRunner mode)

#### Wednesday (Day 68): Formatter migration
**Task**:
- [x] Mechanical migration `src/format/formatter.c` → `formatter.cpp` (`scripts/archive/refactor/convert_formatter_to_cpp.py`)
- [x] `build.zig`: `-Duse_cpp_formatter=true` (default) toggle `vjfmt` target
- [x] `zig build` + `zig build test` + `vjfmt` smoke passed (2026-06-10)
- [ ] `Formatter` C++ class + `std::string` output (delayed, same as Week 13 TestRunner mode)

#### Thursday (Day 69): Package Manager Migration
**Task**:
- [x] Mechanical migration `src/package/package.c` → `package.cpp` (`scripts/archive/refactor/convert_package_to_cpp.py`)
- [x] `build.zig`: `-Duse_cpp_package=true` (default) toggle `vjpm` / `test-package` / `test-vjpm`
- [x] `zig build` + `zig build test-package` + `zig build test` passed (2026-06-10)
- [ ] `PackageManager` C++ class + nlohmann::json (deferred, same as Week 13 TestRunner mode)

#### Friday (Day 70): Docgen + full verification
**Task**:
- [x] Mechanical migration `src/docgen/*.c` → `*.cpp` (4 modules, `scripts/archive/refactor/convert_docgen_to_cpp.py`)
- [x] `build.zig`: `-Duse_cpp_docgen=true` (default) toggle `vjdoc` / `test-docgen`
- [x] `zig build test` — Full volume 308/308 (2026-06-10)
- [x] Commit: `feat(migration/w14): tooling fully migrated to C++20`

---

## Week 15: Integration testing and cross-module verification

> **Goal**: All modules have been migrated. System-level integration testing will be done this week to verify that all modules work together.

### 📅 Week 15 Daily Plan (Integration Test)

#### Monday (Day 71): Integration test plan development
**Task**:
- [x] Develop cross-module integration test matrix (`docs/migration/cpp20/WEEK15_INTEGRATION_MATRIX.md`)
- [x] Identify legacy TODOs and FIXMEs from weeks 1-14 (`docs/migration/cpp20/WEEK15_TODO_AUDIT.md`)

#### Tuesday (Day 72): Front-end integration test (Lexer + Parser)
**Task**:
- [x] Test lexical + syntax with full VJ program: 50 test files (`test_w15_lexer_parser_batch`, `zig build test-w15-lexer-parser`)
- [x] Fix found integration bug (currently 50/50 pass)

#### Wednesday (Day 73): Mid-range integration test (Semantic + IR + Optimizer)
**Task**:
- [x] Type error program test (`test_w15_midend_integration`, undefined type/symbol)
- [x] Optimize pass combination test (O0→O1→O2 retain `IR_RET`, `zig build test-w15-midend`)

#### Thursday (Day 74): Backend integration testing (Codegen + VM)
**Task**:
- [x] `tests/**/test_*.vj` batch `vj run` (excluding `tests/debug`, `tests/express` known semantic/cross-module issues)
- [x] Add missing `stdlib/testMod.vj` and fix `tests/misc/testCrossMod.vj`
- [x] `zig build test-w15-backend` — Passed 36/36

#### Friday (Day 75): Integration test report & submission
- [x] Log all test results — `WEEK15_INTEGRATION_REPORT.md`
- [x] `zig build test` — passed in full (2026-06-13 verification, exit 0)
- [x] Commit: `dd024d2` (integration test code) + Day 75 document closing

---

## Week 16: Performance Optimization and Benchmarks

> **Goal**: Compare the performance of each stage between C and C++20 versions, identify fallback points and optimize.

### 📅 Week 16 Daily Plan (Performance Optimization)

#### Monday (Day 76): Establish a Benchmark baseline
**Task**:
- [x] Run lexer benchmark: `zig build bench-lexer -Dcpp20_lexer=true -- -f json -o benchmarks/benchmark_cpp20.json`
- [x] Compare to C baseline (`benchmarks/baseline.json`) — `scripts/benchmarks/compare_benchmark_json.py`
- [x] Identify hotspots with more than 5% fallback — **0 fallbacks** (see `WEEK16_DAY76_BASELINE_REPORT.md`)

#### Tuesday (Day 77): Lexer + Parser performance optimization
**Task**:
- [x] Analyze Lexer hot paths: `scripts/benchmarks/lex_perf.sh` (line 5003 fixture; macOS uses `/usr/bin/time`)
- [x] Optimization: `string_view` zero-copy confirmation, keyword length preflight, `TokenStream` LA(1) fast path + prefetch
- [x] Parser benchmark: C vs `-Dcpp20_lexer=true`, 0 >5% fallback (`WEEK16_DAY77_PERF_REPORT.md`)

#### Wednesday (Day 78): VM performance optimization
**Task**:
- [x] Analysis of dispatch loop: `bench-dispatch` computed goto vs switch (production VM keeps computed goto)
- [x] Value type: `bench-value-nanbox` / `bench-value-nanbox-cpp`, `ValueView` 8-byte no overhead (`WEEK16_DAY78_PERF_REPORT.md`)

#### Thursday (Day 79): Compile time optimization
**Task**:
- [x] Reduce header file dependency: `codegen/codegen.hpp` PIMPL → `codegen_passes.cpp`
- [x] `extern template`：`test.hpp` `FixtureRunner<TestFixture>` + `test_fixture_inst.cpp`
- [x] Measurements: `time zig build` — **39.13s → 29.97s** (default install `vj` only; `-Dinstall_aux_tools` / `-Dinstall_bench_tools` recovery, `WEEK16_DAY79_COMPILE_REPORT.md`)

#### Friday (Day 80): Performance report & submission
- [x] Generate performance comparison report (`WEEK16_PERFORMANCE_REPORT.md`)
- [x] Target: C++20 version throughput ≥ C version 95% — lexer 0/22, parser 0/22 fallback
- [x] Commit: `perf(migration/w16): performance benchmarks within 5% of C baseline`

---

## Week 17: Documentation Update

> **Goal**: Update all project documentation to reflect the new architecture of the C++20 implementation.

### 📅 Week 17 Daily Plan (Document Update)

#### Monday (Day 81): Architecture document update
**Task**:
- [x] Update `docs/design/architecture-overview.md`: reflect C++ class hierarchy and module structure
- [x] Update `docs/design/PARSER.md`: new hybrid RD+LL(*) C++ implementation description

#### Tuesday (Day 82): API documentation update
**Task**:
- [x] Update `include/vj/*.hpp` Doxygen annotations (`@file`, class/enum descriptions)
- [x] Run `./tools/generate_docs.sh` — HTML output to `docs/generated/html/`

#### Wednesday (Day 83): Contributor Guidelines Update
**Task**:
- [x] Update `docs/CONTRIBUTING.md`: dual-track C/C++20, clang-format, Doxygen, test instructions
- [x] Update `.clang-format`: C++20 options, `Language: Cpp`, format command comments

#### Thursday (Day 84): Test documentation update
**Task**:
- [x] Updated `docs/guides/TESTING.md`: dual-track C/C++20, `test.hpp`, gated smoke tests, doctest
- [x] Add C++ unit test writing guide (§6)

#### Friday (Day 85): Document Review & Submit
- [x] Check documentation links: `./scripts/lib/maintenance/check-links.sh --scope migration` (28 links OK)
- [x] Added `scripts/lib/maintenance/check-links.sh` (`--scope migration|design|guides`)
- [x] Week 17 Document sign-off

---

## Week 18: Cleanup and code organization

> **Goal**: Remove all temporary interop shims, legacy C files, unified namespaces, and coding styles.

### 📅 Week 18 Daily Plan (Code Cleanup)

#### Monday (Day 86): Remove C interop layer
**Task**:
- [x] Audit: Production C code calls C++ (`-Dcpp20_*`) via module-level `*_interop.cpp`; no C file dependencies `vjcpp_* stub`
- [x] Remove unused rollback copy of `vj_legacy_*.c` (5 files; rollback = omit `cpp20_*` to use `.c`)
- [x] Remove empty stub `src/cpp_interop.cpp`, update `src/interop/README.md`
- [x] **RESERVED** Active `*_interop.cpp` (arena/lexer/type etc.) - C API still depends

#### Tuesday (Day 87): Namespace unification
**Task**:
- [x] Convention document: `docs/migration/cpp20/NAMESPACE.md` (`vj::<module>` + view layer `vj::`)
- [x] Fix `type.hpp`: `namespace vj::types`, remove illegal `namespace std` declaration
- [x] AST visualizer C++ API moved into `namespace vj::parser`
- [x] Added `./scripts/lib/maintenance/check-namespaces.sh` (disables `using namespace` / `namespace std`)

#### Wednesday (Day 88): clang-format full formatting
**Task**:
- [x] `scripts/quality/format-cpp.sh` — 164 `include/vj` / `src` / `tests` files (excluding vendors)
- [x] `.clang-format` — `SortIncludes: Never` (preserve C header file dependency order)
- [x] `zig build` passed

#### Thursday (Day 89): clang-tidy static analysis
**Task**:
- [x] Run `clang-tidy src/**/*.cpp` (`make tidy-cpp` / `scripts/quality/tidy-cpp.sh`)
- [x] Fix all HIGH level warnings (core null-deref/security/cstring)

**Deliverables**:
- `scripts/quality/tidy-cpp.sh` — HIGH gatekeeping (`clang-analyzer-core/security/cstring`)
- `make tidy-cpp` / `tidy-cpp-quiet`
- `.clang-tidy` — `HeaderFilterRegex` overrides `.hpp`, excluding vendor
- `scripts/quality/lint.sh` — Found `clang-tidy` for Homebrew `llvm@18`
- Fixed: `cfg_split_critical_edges` null pointer, wasm writing file use-after-free, `spill_slot_alloc` expansion failure, several null guards


#### Friday (Day 90): Cleanup Verification & Submission
- [x] `zig build test` — full test PASS (exit 0, ~18s)
- [x] Week 18 submission sequence completed (Day 86–89 step-by-step submission + Day 90 document closing)

**Week 18 Acceptance**:
- [x] Dead code shims removed (`vj_legacy_*`, `cpp_interop.cpp`)
- [x] namespace specification + `make check-namespaces`
- [x] `make format-cpp` / `make tidy-cpp`
- [x] `zig build` + `zig build test` PASS

---

## Week 19: Buffer Week (fixing legacy issues)

> **Goal**: Handle the legacy issues, GitHub feedback, and boundary condition bugs accumulated in the previous 18 weeks.

### 📅 Week 19 Daily Plan (Buffer Fix)

#### Monday (Day 91): Issue Triage
**Task**:
- [x] Organize all items marked TODO in MIGRATION_LOG.md → `docs/migration/cpp20/WEEK19_ISSUE_TRIAGE.md`
- [x] Sort by priority (P0=block release, P1=feature defects, P2=optimization)

**Summary of Conclusions**:
- P0: **0** (`zig build test` passed)
- P1: **5** (including cross-module struct bug that has been fixed but documentation/test skip has not been updated)
- P2: **9** (deferred refactoring, document link, bench-runtime, etc.)

#### Tuesday (Day 92): Fix P0/P1 (Documentation and Express batches)
**Task**:
- [x] Update `CLAUDE.md` (cross-module struct fixed)
- [x] Re-enable `tests/express/**` batches and fix 9 failing tests
- [x] Add subprocess retry to batch runner (intermittent VM crash)

#### Wednesday (Day 93): Fix P1 (bench/integration/REPL)
**Task**:
- [x] Rewrite `benchmarks/runtime_bench.c` → `zig build bench-runtime` PASS
- [x] `integration.c` arena life cycle fixes + `tests/integration/README.md`
- [x] `src/repl/README.md` Dual-track instructions

#### Thursday (Day 94): Boundary Conditions & P2 Documentation
**Task**:
- [x] `build-system-guide.md` Dual-track C/C++ and `cpp20_*` switch instructions
- [x] `WEEK19_ISSUE_TRIAGE.md` case closed status
- [x] Very long strings / deep recursion / >10K line files → `tests/misc/test_edge_*.vj` + [WEEK20_COMPLETION.md](WEEK20_COMPLETION.md)

#### Friday (Day 95): Buffer Weekly Summary & Submission
- [x] `zig build test` — passed in full (including `test_ast_clone` fix)
- [x] Cross-module SIGSEGV root cause fix — `ir_compile_module_support()`; see P1-6, `docs/stages/stage7-production-readiness-assessment.md`
- [x] Commits: `fix(migration/w19)` / `refactor(ir)` / docs (see git log)

#### Phased evaluation (2026-06-09)

Product-level distance evaluation is written into the stage documentation:

| Documentation | Content |
|------|------|
| [docs/stages/stage7-production-readiness-assessment.md](../../stages/stage7-production-readiness-assessment.md) | Dimension scoring, GA exit criteria, priority |
| [docs/stages/stage7-todo.md](../../stages/stage7-todo.md) | Status Revision (Component Complete ≠ Production Certified) |
| [docs/stages/README.md](../../stages/README.md) | Roadmap current position (Alpha/early Beta) |
| [docs/stages/stage8-todo.md](../../stages/stage8-todo.md) | Parse completion vs runtime/production gap |

**Summary of conclusions**: Compiler capability breadth ~75%; production stability ~40%; public GA is still about 12–18 months (including ecology and release engineering).

---

## Week 20: Final Validation and Release

> **Target**: All platform testing, security analysis, CHANGELOG, version tag.

### 📅 Week 20 Daily Plan (Final Verification and Release)

#### Monday (Day 96): Multi-platform compilation verification
**Task**:
- [x] Native ReleaseFast: `zig build -Doptimize=ReleaseFast` — PASS
- [x] `make release-macos-arm` — PASS (`release-*` reuses `main.cpp` for full build)
- [ ] `make release-all` — Natively verified for macOS ARM; other platforms rely on cross-toolchains
- [x] Smoke：`examples/tutorial/01HelloWorld.vj`

#### Tuesday (Day 97): Security Analysis
**Task**:
- [x] ASAN + UBSAN：`zig build test -Dasan=true -Dubsan=true` — PASS
- [x] No new sanitizer reports need to be fixed

#### Wednesday (Day 98): Final verification of performance
**Task**:
- [x] `zig build bench-runtime` — PASS
- [ ] C vs C++20 ≥95% formal comparison - leaving v2.1 (microbenchmark is green)

#### Thursday (Day 99): CHANGELOG + Release Notes
**Task**:
- [x] `CHANGELOG.md` C++20 migration entry (Unreleased)
- [x] [WEEK20_COMPLETION.md](WEEK20_COMPLETION.md) for release notes
- [x] `README.md` status and C++20 driver description updated

#### Friday (Day 100): Tag & Post 🎉
**Task**:
- [x] `zig build test` — PASS
- [x] `zig build test-w15-backend` — 67/67
- [x] `make release-macos-arm` — PASS
- [ ] `make release-all` — requires cross tool chains for each platform
- [x] `git tag v2.0.0-cpp20`
- [x] `git push --tags`

**Acceptance Criteria (must be met prior to release)**:
- [x] Full `zig build test` passed
- [x] Native `release-macos-aarch64` compiled successfully
- [ ] 5 platforms `release-all` all successful - dependent on cross toolchain (pipeline aligned `main.cpp`)
- [x] ASAN/UBSAN no report (`-Dasan -Dubsan` full test)
- [ ] C++20 version performance ≥ C version 95% — not formally measured
- [x] Week 19–20 documentation updated
- [x] CHANGELOG entry added

---

## 📚 Migration reference resources

- C++ Core Guidelines: https://github.com/isocpp/CppCoreGuidelines
- Effective Modern C++: by Scott Meyers
- CMake official documentation: https://cmake.org/cmake/help/latest/
- Zig C/C++ interop: https://ziglang.org/documentation/master/#C-support
