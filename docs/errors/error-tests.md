# Error Testing Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document describes the testing strategy and patterns for the VJ Language error handling and diagnostic system.

## Table of Contents

- [Overview](#overview)
- [Test Categories](#test-categories)
- [Test Framework](#test-framework)
- [Writing Error Tests](#writing-error-tests)
- [Snapshot Testing](#snapshot-testing)
- [Test Patterns](#test-patterns)
- [Coverage Requirements](#coverage-requirements)
- [Running Tests](#running-tests)

---

## Overview

Error testing ensures that:

1. Correct errors are emitted for invalid code
2. Error messages are clear and helpful
3. Source locations are accurate
4. Suggestions are appropriate and machine-applicable
5. Error recovery allows continued parsing

### Test File Organization

```
tests/
├── errors/
│   ├── syntax/           # Syntax error tests
│   ├── types/            # Type error tests
│   ├── names/            # Name resolution error tests
│   ├── lifetimes/        # Lifetime error tests
│   ├── semantic/         # Semantic error tests
│   └── recovery/         # Error recovery tests
├── diagnostics/
│   ├── test_error_context.c
│   ├── test_error_format.c
│   ├── test_suggestions.c
│   └── test_error_codes.c
└── snapshots/
    └── errors/           # Expected error output snapshots
```

---

## Test Categories

### 1. Error Detection Tests

Verify that specific errors are detected:

```c
TEST(detect_undefined_variable) {
    const char* source = "fn main() { print(x); }";
    
    Compiler* compiler = compiler_create();
    CompileResult result = compiler_compile_string(compiler, source);
    
    ASSERT_FALSE(result.success);
    ASSERT_EQ(1, error_context_error_count(result.errors));
    ASSERT_ERROR_CODE(E0301, result.errors);
    
    compiler_destroy(compiler);
}
```

### 2. Error Location Tests

Verify correct source locations:

```c
TEST(error_location_accuracy) {
    const char* source = 
        "fn main() {\n"
        "    let x = undefined_var;\n"
        "}";
    
    Compiler* compiler = compiler_create();
    CompileResult result = compiler_compile_string(compiler, source);
    
    Diagnostic* diag = error_context_first_error(result.errors);
    ASSERT_EQ(2, diag->location.line);
    ASSERT_EQ(13, diag->location.column);
    
    compiler_destroy(compiler);
}
```

### 3. Error Message Tests

Verify message content:

```c
TEST(error_message_content) {
    const char* source = "let x: i32 = \"hello\";";
    
    CompileResult result = compile_string(source);
    Diagnostic* diag = first_error(result);
    
    ASSERT_STR_CONTAINS(diag->message, "mismatched types");
    ASSERT_STR_CONTAINS(diag->message, "expected `i32`");
    ASSERT_STR_CONTAINS(diag->message, "found `str`");
    
    cleanup(result);
}
```

### 4. Suggestion Tests

Verify suggestions are generated:

```c
TEST(typo_suggestion) {
    const char* source = 
        "fn process() {}\n"
        "fn main() { processs(); }";  // typo
    
    CompileResult result = compile_string(source);
    Diagnostic* diag = first_error(result);
    
    ASSERT_NOT_NULL(diag->suggestions);
    ASSERT_STR_EQ("did you mean `process`?", diag->suggestions->message);
    
    cleanup(result);
}
```

### 5. Recovery Tests

Verify parser continues after errors:

```c
TEST(parser_recovery) {
    const char* source = 
        "fn bad_fn( {\n"    // Missing closing paren
        "fn good_fn() {}\n";
    
    CompileResult result = compile_string(source);
    
    // Should find error but continue parsing
    ASSERT_TRUE(error_context_has_errors(result.errors));
    
    // Should still find the second function
    ASSERT_NOT_NULL(ast_find_function(result.ast, "good_fn"));
    
    cleanup(result);
}
```

---

## Test Framework

### Error Test Macros

```c
// tests/test_errors.h

#ifndef TEST_ERRORS_H
#define TEST_ERRORS_H

#include "test.h"
#include "vj/semantic_error.hpp"

// Compile and return result
#define COMPILE_TEST(source) \
    CompileResult __result = compile_string(source)

// Assert specific error code exists
#define ASSERT_ERROR_CODE(code, ctx) \
    ASSERT_TRUE_MSG(error_context_has_code(ctx, code), \
        "Expected error code " #code)

// Assert no errors
#define ASSERT_NO_ERRORS(ctx) \
    ASSERT_FALSE_MSG(error_context_has_errors(ctx), \
        "Expected no errors but found %zu", error_context_error_count(ctx))

// Assert error count
#define ASSERT_ERROR_COUNT(expected, ctx) \
    ASSERT_EQ_MSG(expected, error_context_error_count(ctx), \
        "Expected %d errors, found %zu", expected, error_context_error_count(ctx))

// Assert warning count  
#define ASSERT_WARNING_COUNT(expected, ctx) \
    ASSERT_EQ_MSG(expected, error_context_warning_count(ctx), \
        "Expected %d warnings, found %zu", expected, error_context_warning_count(ctx))

// Assert error at location
#define ASSERT_ERROR_AT(ctx, code, line, col) \
    do { \
        Diagnostic* d = error_context_find_code(ctx, code); \
        ASSERT_NOT_NULL(d); \
        ASSERT_EQ(line, d->location.line); \
        ASSERT_EQ(col, d->location.column); \
    } while(0)

// Assert error message contains text
#define ASSERT_ERROR_CONTAINS(ctx, text) \
    ASSERT_TRUE_MSG(error_context_message_contains(ctx, text), \
        "No error message contains: %s", text)

// Assert has suggestion
#define ASSERT_HAS_SUGGESTION(diag) \
    ASSERT_NOT_NULL_MSG(diag->suggestions, \
        "Expected suggestion for error")

// Assert suggestion is machine-applicable
#define ASSERT_MACHINE_APPLICABLE(diag) \
    ASSERT_TRUE_MSG(diag->suggestions && \
        diag->suggestions->applicability == APPLY_MACHINE, \
        "Expected machine-applicable suggestion")

#endif // TEST_ERRORS_H
```

### Test Helpers

```cpp
// tests/error_test_utils.cpp

#include "error_test_utils.h"

// Compile string and return result
CompileResult compile_string(const char* source) {
    Compiler* compiler = compiler_create();
    CompileResult result = compiler_compile_string(compiler, source);
    result.compiler = compiler;  // Keep for cleanup
    return result;
}

// Compile file and return result
CompileResult compile_file(const char* path) {
    Compiler* compiler = compiler_create();
    CompileResult result = compiler_compile_file(compiler, path);
    result.compiler = compiler;
    return result;
}

// Get first error diagnostic
Diagnostic* first_error(CompileResult result) {
    return error_context_first_error(result.errors);
}

// Check if error context has specific code
bool error_context_has_code(ErrorContext* ctx, ErrorCode code) {
    for (Diagnostic* d = ctx->diagnostics->head; d; d = d->next) {
        if (d->code == code) return true;
    }
    return false;
}

// Find diagnostic by code
Diagnostic* error_context_find_code(ErrorContext* ctx, ErrorCode code) {
    for (Diagnostic* d = ctx->diagnostics->head; d; d = d->next) {
        if (d->code == code) return d;
    }
    return NULL;
}

// Check if any message contains text
bool error_context_message_contains(ErrorContext* ctx, const char* text) {
    for (Diagnostic* d = ctx->diagnostics->head; d; d = d->next) {
        if (strstr(d->message, text)) return true;
    }
    return false;
}

// Cleanup
void cleanup(CompileResult result) {
    if (result.compiler) {
        compiler_destroy(result.compiler);
    }
}
```

---

## Writing Error Tests

### Basic Error Test

```cpp
// tests/errors/syntax/test_expected_semicolon.cpp

#include "test_errors.h"

TEST(expected_semicolon_after_let) {
    COMPILE_TEST("let x = 42");
    
    ASSERT_ERROR_CODE(E0101, __result.errors);
    ASSERT_ERROR_CONTAINS(__result.errors, "expected `;`");
    
    cleanup(__result);
}

TEST(expected_semicolon_after_return) {
    COMPILE_TEST("fn f() { return 42 }");
    
    ASSERT_ERROR_CODE(E0101, __result.errors);
    
    cleanup(__result);
}

int main(void) {
    RUN_TEST(expected_semicolon_after_let);
    RUN_TEST(expected_semicolon_after_return);
    return TEST_REPORT();
}
```

### Type Error Test

```cpp
// tests/errors/types/test_type_mismatch.cpp

#include "test_errors.h"

TEST(return_type_mismatch) {
    const char* source = 
        "fn get_number() -> i32 {\n"
        "    return \"hello\";\n"
        "}";
    
    COMPILE_TEST(source);
    
    ASSERT_ERROR_CODE(E0201, __result.errors);
    ASSERT_ERROR_AT(__result.errors, E0201, 2, 12);
    
    Diagnostic* diag = first_error(__result);
    ASSERT_STR_CONTAINS(diag->message, "expected `i32`");
    ASSERT_STR_CONTAINS(diag->message, "found `str`");
    
    cleanup(__result);
}

TEST(argument_type_mismatch) {
    const char* source = 
        "fn takes_int(x: i32) {}\n"
        "fn main() { takes_int(\"hello\"); }";
    
    COMPILE_TEST(source);
    
    ASSERT_ERROR_CODE(E0201, __result.errors);
    ASSERT_ERROR_CONTAINS(__result.errors, "expected `i32`");
    
    cleanup(__result);
}
```

### Suggestion Test

```cpp
// tests/errors/test_suggestions.cpp

#include "test_errors.h"

TEST(typo_in_function_name) {
    const char* source = 
        "fn calculate() -> i32 { 42 }\n"
        "fn main() { calculat(); }";  // Missing 'e'
    
    COMPILE_TEST(source);
    
    ASSERT_ERROR_CODE(E0302, __result.errors);
    
    Diagnostic* diag = first_error(__result);
    ASSERT_HAS_SUGGESTION(diag);
    ASSERT_STR_CONTAINS(diag->suggestions->message, "calculate");
    
    cleanup(__result);
}

TEST(missing_import_suggestion) {
    const char* source = 
        "fn main() {\n"
        "    let map: HashMap<str, i32>;\n"
        "}";
    
    COMPILE_TEST(source);
    
    ASSERT_ERROR_CODE(E0303, __result.errors);
    
    Diagnostic* diag = first_error(__result);
    ASSERT_HAS_SUGGESTION(diag);
    ASSERT_STR_CONTAINS(diag->suggestions->message, "import std.collections.HashMap");
    
    cleanup(__result);
}

TEST(machine_applicable_fix) {
    const char* source = "let x = 42";  // Missing semicolon
    
    COMPILE_TEST(source);
    
    Diagnostic* diag = first_error(__result);
    ASSERT_MACHINE_APPLICABLE(diag);
    
    // Apply the fix
    char* fixed = apply_suggestion(source, diag->suggestions);
    ASSERT_STR_EQ("let x = 42;", fixed);
    free(fixed);
    
    cleanup(__result);
}
```

---

## Snapshot Testing

### Creating Snapshots

Store expected error output for comparison:

```cpp
// tests/snapshots/run_snapshot_tests.cpp

#include "test.h"
#include "snapshot.h"

TEST(snapshot_undefined_variable) {
    const char* input = "fn main() { print(undefined); }";
    char* output = compile_and_get_errors(input);
    
    ASSERT_SNAPSHOT("errors/undefined_variable.txt", output);
    
    free(output);
}
```

### Snapshot File Format

```
// tests/snapshots/errors/undefined_variable.txt

error[E0301]: cannot find value `undefined` in this scope
  --> <input>:1:19
   |
 1 | fn main() { print(undefined); }
   |                   ^^^^^^^^^ not found in this scope
```

### Updating Snapshots

```bash
# Update all snapshots
VJ_UPDATE_SNAPSHOTS=1 zig build test_snapshots

# Or selectively
VJ_UPDATE_SNAPSHOTS=1 zig build test_snapshot_undefined
```

### Snapshot Comparison

```cpp
// tests/snapshot.cpp

bool compare_snapshot(const char* name, const char* actual) {
    char path[256];
    snprintf(path, sizeof(path), "tests/snapshots/%s", name);
    
    char* expected = read_file(path);
    if (!expected) {
        if (getenv("VJ_UPDATE_SNAPSHOTS")) {
            write_file(path, actual);
            return true;
        }
        fprintf(stderr, "Snapshot not found: %s\n", path);
        return false;
    }
    
    bool match = strcmp(expected, actual) == 0;
    
    if (!match && getenv("VJ_UPDATE_SNAPSHOTS")) {
        write_file(path, actual);
        match = true;
    }
    
    free(expected);
    return match;
}
```

---

## Test Patterns

### Pattern 1: Exhaustive Error Code Coverage

Test every error code:

```cpp
// tests/errors/test_all_error_codes.cpp

// E0101: Expected token
TEST(E0101_expected_semicolon) { /* ... */ }
TEST(E0101_expected_paren) { /* ... */ }
TEST(E0101_expected_brace) { /* ... */ }

// E0102: Unexpected token
TEST(E0102_unexpected_let) { /* ... */ }
TEST(E0102_unexpected_keyword) { /* ... */ }

// ... continue for all error codes
```

### Pattern 2: Edge Case Testing

```c
TEST(empty_source) {
    COMPILE_TEST("");
    ASSERT_NO_ERRORS(__result.errors);
    cleanup(__result);
}

TEST(whitespace_only) {
    COMPILE_TEST("   \n\t\n   ");
    ASSERT_NO_ERRORS(__result.errors);
    cleanup(__result);
}

TEST(very_long_line) {
    char source[10000];
    memset(source, 'x', 9999);
    source[9999] = '\0';
    
    COMPILE_TEST(source);
    // Should handle gracefully, even if error
    cleanup(__result);
}

TEST(deeply_nested) {
    // Generate deeply nested structure
    char source[10000] = "fn main() { ";
    for (int i = 0; i < 100; i++) {
        strcat(source, "{ ");
    }
    for (int i = 0; i < 100; i++) {
        strcat(source, "} ");
    }
    strcat(source, "}");
    
    COMPILE_TEST(source);
    ASSERT_NO_ERRORS(__result.errors);
    cleanup(__result);
}
```

### Pattern 3: Error Recovery Verification

```c
TEST(continues_after_syntax_error) {
    const char* source = 
        "fn bad( {\n"        // Syntax error
        "fn good() {}\n"     // Should still parse
        "fn also_good() {}"; // Should still parse
    
    COMPILE_TEST(source);
    
    // Has errors
    ASSERT_TRUE(error_context_has_errors(__result.errors));
    
    // But found other functions
    ASTNode* good = ast_find_function(__result.ast, "good");
    ASTNode* also = ast_find_function(__result.ast, "also_good");
    
    ASSERT_NOT_NULL(good);
    ASSERT_NOT_NULL(also);
    
    cleanup(__result);
}

TEST(reports_multiple_errors) {
    const char* source = 
        "fn main() {\n"
        "    undefined1;\n"  // Error 1
        "    undefined2;\n"  // Error 2
        "    undefined3;\n"  // Error 3
        "}";
    
    COMPILE_TEST(source);
    
    // Should report all three errors
    ASSERT_ERROR_COUNT(3, __result.errors);
    
    cleanup(__result);
}
```

### Pattern 4: Multiple Error Types

```c
TEST(cascading_errors) {
    const char* source = 
        "fn main() {\n"
        "    let x = undefined;\n"  // Name error
        "    let y: i32 = x;\n"     // Type error (from undefined)
        "}";
    
    COMPILE_TEST(source);
    
    // Should have name error
    ASSERT_ERROR_CODE(E0301, __result.errors);
    
    // Should NOT have cascading type error (undefined should be assumed any)
    // This tests error recovery in semantic analysis
    ASSERT_ERROR_COUNT(1, __result.errors);
    
    cleanup(__result);
}
```

---

## Coverage Requirements

### Error Code Coverage

Every error code should have:

1. At least one positive test (error is emitted)
2. Location accuracy test
3. Message content verification
4. Suggestion test (if applicable)

### Coverage Tracking

```bash
# Generate error test coverage report
zig build test_errors 2>&1 | grep -E "^E[0-9]+" | sort -u > tested_codes.txt

# Compare with all defined codes
grep -E "^#define E[0-9]+" include/vj/error_codes.h | \
    awk '{print $2}' | sort -u > all_codes.txt

# Find untested codes
comm -23 all_codes.txt tested_codes.txt
```

### Minimum Coverage

| Category | Requirement |
|----------|-------------|
| Error codes | 100% coverage |
| Error locations | 95% accuracy |
| Suggestions | 80% of applicable cases |
| Recovery | Major constructs covered |

---

## Running Tests

### All Error Tests

```bash
zig build test_errors
```

### Specific Category

```bash
# Syntax errors only
zig build test_errors_syntax

# Type errors only
zig build test_errors_types
```

### With Verbose Output

```bash
zig build test_errors -- --verbose
```

### Snapshot Tests

```bash
# Run snapshot comparisons
zig build test_snapshots

# Update snapshots
VJ_UPDATE_SNAPSHOTS=1 zig build test_snapshots
```

### CI Integration

```yaml
# .github/workflows/ci.yml
- name: Run error tests
  run: zig build test_errors
  
- name: Verify snapshots
  run: zig build test_snapshots
  
- name: Check error code coverage
  run: |
    ./scripts/check_error_coverage.sh
    if [ $? -ne 0 ]; then
      echo "Missing error code tests!"
      exit 1
    fi
```

---

## Example Test File

Complete example of an error test file:

```cpp
// tests/errors/types/test_binary_operators.cpp

#include "test_errors.h"

//
// E0204: Binary operator type errors
//

TEST(cannot_add_string_and_int) {
    COMPILE_TEST("let x = \"hello\" + 5;");
    
    ASSERT_ERROR_CODE(E0204, __result.errors);
    ASSERT_ERROR_CONTAINS(__result.errors, "cannot add");
    ASSERT_ERROR_CONTAINS(__result.errors, "`str`");
    ASSERT_ERROR_CONTAINS(__result.errors, "`i32`");
    
    cleanup(__result);
}

TEST(cannot_subtract_strings) {
    COMPILE_TEST("let x = \"hello\" - \"world\";");
    
    ASSERT_ERROR_CODE(E0204, __result.errors);
    ASSERT_ERROR_CONTAINS(__result.errors, "cannot subtract");
    
    cleanup(__result);
}

TEST(cannot_multiply_bool_and_int) {
    COMPILE_TEST("let x = true * 5;");
    
    ASSERT_ERROR_CODE(E0204, __result.errors);
    
    cleanup(__result);
}

TEST(division_operand_types) {
    COMPILE_TEST("let x = 10.0 / 2;");
    
    // This might be OK (int promoted to float) or error
    // depending on language semantics
    // Adjust test based on design decision
    
    cleanup(__result);
}

TEST(correct_location_for_operator_error) {
    const char* source = 
        "fn main() {\n"
        "    let a = \"x\";\n"
        "    let b = 5;\n"
        "    let c = a + b;\n"  // Error here
        "}";
    
    COMPILE_TEST(source);
    
    ASSERT_ERROR_AT(__result.errors, E0204, 4, 13);
    
    cleanup(__result);
}

TEST(operator_error_shows_both_types) {
    const char* source = "let x = \"str\" + 42;";
    
    COMPILE_TEST(source);
    
    Diagnostic* diag = first_error(__result);
    
    // Should have labels for both operands
    ASSERT_TRUE(diag->spans != NULL);
    ASSERT_GE(diag->spans->count, 2);
    
    cleanup(__result);
}

int main(void) {
    RUN_TEST(cannot_add_string_and_int);
    RUN_TEST(cannot_subtract_strings);
    RUN_TEST(cannot_multiply_bool_and_int);
    RUN_TEST(division_operand_types);
    RUN_TEST(correct_location_for_operator_error);
    RUN_TEST(operator_error_shows_both_types);
    
    return TEST_REPORT();
}
```

---

*Last updated: January 2026*
