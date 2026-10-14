# vjlanguage Testing Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Last Updated**: January 13, 2026  
**Build System**: Zig Build

## Quick Start

```bash
cd vj-language

# Run all tests
zig build test

# Run specific test suite
zig build test-type-checker
```

## Test Suites Overview

| Test Suite | Command | Tests | Description |
|------------|---------|-------|-------------|
| Type Checker | `zig build test-type-checker` | 38 | Type checking for expressions and statements |
| Type System | `zig build test-type` | 42 | Core type definitions and operations |
| Type Compat | `zig build test-type-compat` | 55 | Type compatibility and coercion |
| Type Infer | `zig build test-type-infer` | 34 | Type inference algorithms |
| Semantic | `zig build test-semantic` | 21 | Symbol table and scope management |
| Lexer | `zig build test-lexer` | - | Tokenization tests |
| Parser | `zig build test-parser` | - | AST generation tests |

## Running Tests

### All Type System Tests

```bash
# Run all semantic analysis tests
zig build test-type-checker
zig build test-type
zig build test-type-compat
zig build test-type-infer
zig build test-semantic
```

### Individual Test Suites

#### 1. Type Checker Tests (`test-type-checker`)

Tests the type checking system including expression validation and error detection.

```bash
zig build test-type-checker
```

**What it tests:**
- ✅ Initialization and reset
- ✅ Literal type checking (int, float, string, bool, null)
- ✅ Array literal type checking
- ✅ Binary expression types (arithmetic, comparison, logical)
- ✅ Unary expression types
- ✅ Ternary expression types
- ✅ Error handling and tracking

**Example output:**
```
Running Type Checker Tests
==========================
Initialization Tests:
  Testing checker_init... PASSED
  Testing checker_reset... PASSED
...
Tests passed: 38
Tests failed: 0
```

#### 2. Type System Tests (`test-type`)

Tests core type definitions, creation, and manipulation.

```bash
zig build test-type
```

**What it tests:**
- ✅ Type context initialization
- ✅ Primitive types (int, float, bool, string, void)
- ✅ Array types (dynamic and fixed-size)
- ✅ Function types
- ✅ Struct types
- ✅ Type variables and resolution
- ✅ Type modifiers (nullable, const)
- ✅ Type equality and compatibility
- ✅ Type to string conversion

#### 3. Type Compatibility Tests (`test-type-compat`)

Tests type compatibility checking and coercion rules.

```bash
zig build test-type-compat
```

**What it tests:**
- ✅ Type equality (primitives, arrays, functions, structs)
- ✅ Assignability (implicit conversions)
- ✅ Subtype relationships
- ✅ Type coercion (int→float, null→nullable)
- ✅ Castability
- ✅ Join/meet operations (type union/intersection)
- ✅ Binary and unary operation type results
- ✅ Type categories (arithmetic, comparable, callable)

#### 4. Type Inference Tests (`test-type-infer`)

Tests the type inference engine.

```bash
zig build test-type-infer
```

**What it tests:**
- ✅ Type variable creation
- ✅ Constraint generation
- ✅ Substitution and binding
- ✅ Unification algorithm
- ✅ Constraint solving
- ✅ Expression type inference
- ✅ Program-level inference

#### 5. Semantic Tests (`test-semantic`)

Tests symbol table and scope management.

```bash
zig build test-semantic
```

**What it tests:**
- ✅ Symbol table operations
- ✅ Scope creation and nesting
- ✅ Name resolution
- ✅ Symbol lookup

## Test File Locations

```
tests/
├── lexer/
│   ├── test_lexer.c
│   ├── test_hello_vj.c
│   └── test_lexer_comprehensive.c
├── parser/
│   └── test_parser.c
├── semantic/
│   ├── test_symbol_table.c
│   └── README.md
├── utils/
│   ├── test_vector.c
│   ├── test_hashtable.c
│   ├── test_buffer.c
│   └── test_arena.c
├── test_type.c
├── test_type_checker.c
├── test_type_compat.c
└── test_type_infer.c
```

## Writing New Tests

### Test File Template

```c
#include <stdio.h>
#include <assert.h>
#include "vj/type_checker.hpp"
#include "vj/arena.hpp"

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) \
    printf("  Testing %s... ", #name); \
    test_##name(); \
    printf("PASSED\n"); \
    tests_passed++;

static void test_example(void) {
    // Setup
    Arena arena;
    arena_init(&arena, 4096);
    
    // Test logic
    assert(1 == 1);
    
    // Cleanup
    arena_destroy(&arena);
}

int main(void) {
    printf("Running My Tests\n");
    printf("================\n\n");
    
    TEST(example);
    
    printf("\n================\n");
    printf("Tests passed: %d\n", tests_passed);
    printf("Tests failed: %d\n", tests_failed);
    
    return tests_failed > 0 ? 1 : 0;
}
```

### Adding Tests to Build

Add your test to `build.zig`:

```zig
const test_mytest_exe = b.addExecutable(.{
    .name = "test_mytest",
    .root_module = b.createModule(.{
        .target = target,
        .optimize = optimize,
    }),
});
test_mytest_exe.addCSourceFiles(.{
    .files = &.{
        "tests/test_mytest.cpp",
        // Add required source files
    },
    .flags = &.{ "-std=c++20", "-Wall", "-Wextra", "-Wpedantic" },
});
test_mytest_exe.linkLibC();
test_mytest_exe.addIncludePath(b.path("include"));
test_mytest_exe.addIncludePath(b.path("tests"));
const run_test_mytest = b.addRunArtifact(test_mytest_exe);

const test_mytest_step = b.step("test-mytest", "Run my tests");
test_mytest_step.dependOn(&run_test_mytest.step);
```

The formatter is intentionally an independent test line. The default aggregate
`zig build test` does not build or run the AST visualizer executable (which also
contains formatter round-trip cases), the formatter source corpus, or formatter
grammar gates. Run `zig build test-vjfmt` when validating `vjfmt` itself.

## Performance Testing

### Type Checker Performance Stats

The type checker includes performance statistics. To view them:

```c
#include "vj/type_checker.hpp"

// After type checking
type_checker_print_stats(&checker);
```

**Sample output:**
```
=== Type Checker Performance Statistics ===
Total checks: 15234
Fast path hits: 8123 (53.3%)
Cache hits: 5432 (35.7%)
Cache misses: 1679 (11.0%)
Expression cache hits: 2341
Expression cache misses: 3892
==========================================
```

### Benchmarking

```bash
# Build with optimizations
zig build -Doptimize=ReleaseFast

# Run benchmark
$VJ_ARTIFACT_ROOT/bin/bench_parser examples/advanced/01Generics.vj
```

## Troubleshooting

### Test Fails to Compile

1. Check that all required source files are listed in `build.zig`
2. Verify include paths are correct
3. Run with verbose output: `zig build test-xxx --verbose`

### Test Crashes

1. Run with debug build (default)
2. Check for null pointer dereferences
3. Verify arena allocations have sufficient memory

### Test Hangs

1. Check for infinite loops in type resolution
2. Verify unification terminates (occurs check)
3. Add timeout: `timeout 30 zig build test-xxx`

## Continuous Integration

### GitHub Actions Example

```yaml
name: Tests
on: [push, pull_request]

jobs:
  test:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v3
      - name: Install Zig
        uses: goto-bus-stop/setup-zig@v2
        with:
          version: 0.16.0
      - name: Build
        run: zig build
      - name: Run Type Checker Tests
        run: zig build test-type-checker
      - name: Run All Type Tests
        run: |
          zig build test-type
          zig build test-type-compat
          zig build test-type-infer
          zig build test-semantic
```

## Test Coverage Goals

| Component | Current | Target |
|-----------|---------|--------|
| Type Checker | 85% | 90% |
| Type System | 90% | 95% |
| Type Compat | 95% | 95% |
| Type Infer | 80% | 90% |
| Semantic | 75% | 85% |

## Quick Reference

```bash
# All type system tests at once
zig build test-type-checker && \
zig build test-type && \
zig build test-type-compat && \
zig build test-type-infer && \
zig build test-semantic

# Build and test
zig build && zig build test-type-checker

# Clean build and test
rm -rf zig-out && zig build test-type-checker

# Run with verbose output
zig build test-type-checker --verbose
```

---

**Questions?** Check [CONTRIBUTING.md](../CONTRIBUTING.md) or open an issue.
