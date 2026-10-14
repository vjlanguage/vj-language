# vjlanguage Code Style Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document defines the coding standards and style guidelines for the vjlanguage project.

## Overview

Consistent code style improves readability, maintainability, and collaboration. All contributors should follow these guidelines.

## Scope

This document is the implementation-language style guide for the VJ repository itself:

- `C` and `C++` sources in `src/`, `include/`, tooling, and runtime code follow this document
- `VJ` source files (`.vj`) are a separate product surface and must follow the VJ language naming policy in [vj-style-guide.md](vj-style-guide.md)

Do not apply the implementation-language `snake_case` rules in this file to user-facing VJ source code.

## C++20 Implementation Style

Project-owned implementation under `src/` uses C++20 `.cpp` files and the
public headers under `include/vj/`. Legacy C-shaped compatibility conventions
are not a public API contract and do not authorize new project-owned `.c`
implementations under `src/`.

### File Organization

```cpp
// 1. License/Copyright header (if applicable)
// 2. Include guard (for headers)
// 3. System includes (alphabetical)
// 4. Project includes (alphabetical)
// 5. Macros and constants
// 6. Type definitions
// 7. Static/private declarations
// 8. Public function implementations
// 9. Static/private function implementations
```

**Example:**

```cpp
// vj/lexer.hpp - Lexer implementation for vjlanguage

#ifndef VJ_LEXER_HPP
#define VJ_LEXER_HPP

#include <stddef.h>

#include "vj/token.hpp"

// ... content ...

#endif // VJ_LEXER_HPP
```

### Naming Conventions

| Element | Convention | Example |
|---------|-----------|---------|
| Files | lowercase with underscores | `hash_table.c` |
| Functions | `snake_case` | `lexer_next_token()` |
| Types/Structs | `PascalCase` | `HashTable`, `Token` |
| Enums | `PascalCase` with `UPPER_CASE` values | `TokenType`, `TOKEN_INTEGER` |
| Constants/Macros | `UPPER_CASE` | `MAX_BUFFER_SIZE` |
| Local variables | `snake_case` | `token_count` |
| Global variables | `g_snake_case` (avoid when possible) | `g_error_count` |
| Static variables | `s_snake_case` | `s_instance` |

### Prefixes

All public symbols should be prefixed with `vj_` or module name:

```c
// Good
Token* lexer_next_token(Lexer* lexer);
void vector_push(Vector* vec, void* item);
HashTable* hashtable_create(size_t capacity);

// Bad
Token* next_token(Lexer* lexer);
void push(Vector* vec, void* item);
```

### Indentation and Spacing

- **Indentation**: 4 spaces (no tabs)
- **Line length**: Maximum 100 characters
- **Braces**: K&R style (opening brace on same line)

```c
// Good
if (condition) {
    do_something();
} else {
    do_other_thing();
}

// Function definitions - brace on same line
void function_name(int param) {
    // body
}

// Bad - Allman style (not used in this project)
if (condition)
{
    do_something();
}
```

### Spacing Rules

```c
// Operators - spaces around binary operators
int result = a + b * c;
bool valid = (x > 0) && (y < 100);

// No space after function name
lexer_next_token(lexer);  // Good
lexer_next_token (lexer); // Bad

// Space after keywords
if (condition)    // Good
if(condition)     // Bad

while (running)   // Good
while(running)    // Bad

// No space inside parentheses
func(a, b, c);    // Good
func( a, b, c );  // Bad

// Space after commas
func(a, b, c);    // Good
func(a,b,c);      // Bad

// Pointer declarations - asterisk with type
Token* token;     // Good
Token *token;     // Acceptable
Token * token;    // Bad
```

### Comments

```c
// Single-line comments for brief explanations
int count = 0;  // Initialize counter

/*
 * Multi-line comments for detailed explanations.
 * Use this style for function documentation.
 */

/**
 * @brief Brief description of function.
 * 
 * Detailed description if needed.
 * 
 * @param lexer The lexer instance
 * @return The next token, or NULL on error
 */
Token* lexer_next_token(Lexer* lexer);

// TODO: Description of what needs to be done
// FIXME: Description of bug to fix
// NOTE: Important information
// HACK: Temporary workaround (include ticket/issue number)
```

### Functions

```c
// Function declarations - one parameter per line if too long
Token* lexer_scan_token(
    Lexer* lexer,
    const char* source,
    size_t length,
    LexerOptions* options
);

// Short functions can have parameters on one line
void vector_push(Vector* vec, void* item);

// Return early for error conditions
void* hashtable_get(HashTable* table, const char* key) {
    if (table == NULL || key == NULL) {
        return NULL;
    }
    
    // Main logic...
}

// One blank line between functions
void first_function(void) {
    // ...
}

void second_function(void) {
    // ...
}
```

### Structs and Types

```c
// Struct definitions with typedef
typedef struct {
    void** data;
    size_t size;
    size_t capacity;
} Vector;

// Opaque types (forward declarations)
typedef struct Lexer Lexer;

// Enum with explicit values for serialization
typedef enum {
    TOKEN_EOF = 0,
    TOKEN_ERROR = 1,
    TOKEN_INTEGER = 2,
    // ...
} TokenType;
```

### Control Structures

```c
// Always use braces, even for single statements
if (condition) {
    single_statement();
}

// Switch statements
switch (type) {
    case TOKEN_INTEGER:
        handle_integer();
        break;
    case TOKEN_STRING:
        handle_string();
        break;
    default:
        handle_unknown();
        break;
}

// Complex conditions - break into multiple lines
if (token->type == TOKEN_INTEGER &&
    token->length > 0 &&
    is_valid_number(token)) {
    process_number(token);
}
```

### Memory Management

```c
// Always check allocation results
void* ptr = malloc(size);
if (ptr == NULL) {
    return NULL;  // or handle error
}

// Use sizeof with variable, not type
Token* tokens = malloc(count * sizeof(*tokens));  // Good
Token* tokens = malloc(count * sizeof(Token));    // Acceptable

// Free in reverse order of allocation
void cleanup(Context* ctx) {
    free(ctx->buffer);
    free(ctx->tokens);
    free(ctx);
}

// Set pointers to NULL after free (optional but recommended)
free(ptr);
ptr = NULL;
```

### Error Handling

```c
// Return NULL for pointer functions on error
Token* create_token(void) {
    Token* token = malloc(sizeof(Token));
    if (token == NULL) {
        return NULL;
    }
    // ...
    return token;
}

// Return bool for success/failure
bool hashtable_set(HashTable* table, const char* key, void* value) {
    if (table == NULL || key == NULL) {
        return false;
    }
    // ...
    return true;
}

// Use assertions for programmer errors (debug only)
#include <assert.h>

void vector_get(Vector* vec, size_t index) {
    assert(vec != NULL);
    assert(index < vec->size);
    // ...
}
```

### Header Files

```c
// Include guards - use full path
#ifndef VJ_UTILS_VECTOR_H
#define VJ_UTILS_VECTOR_H

// C++ compatibility
#ifdef __cplusplus
extern "C" {
#endif

// Forward declarations instead of includes when possible
typedef struct Token Token;

// Public API only in headers
Vector* vector_create(void);
void vector_destroy(Vector* vec);

#ifdef __cplusplus
}
#endif

#endif // VJ_UTILS_VECTOR_H
```

### Macros

```c
// Use UPPER_CASE for macro names
#define MAX_BUFFER_SIZE 4096
#define ARRAY_LENGTH(arr) (sizeof(arr) / sizeof((arr)[0]))

// Wrap macro arguments in parentheses
#define MIN(a, b) ((a) < (b) ? (a) : (b))

// Use do-while for multi-statement macros
#define LOG_ERROR(msg) \
    do { \
        fprintf(stderr, "ERROR: %s\n", msg); \
        error_count++; \
    } while (0)

// Prefer inline functions over complex macros
static inline int max(int a, int b) {
    return a > b ? a : b;
}
```

## Zig Build Files

### build.zig Style

```zig
// Group related configurations
const exe = b.addExecutable(.{
    .name = "vj",
    .root_module = b.createModule(.{
        .target = target,
        .optimize = optimize,
    }),
});

// One source file per line in arrays
exe.addCSourceFiles(.{
    .files = &.{
        "src/main.cpp",
        "src/lexer/lexer.cpp",
        "src/lexer/token.cpp",
    },
    .flags = &.{
        "-std=c++20",
        "-Wall",
        "-Wextra",
    },
});
```

In the real build graph, keep project-owned C++ source registration in the
existing shared `addCompilerCore*` helpers rather than creating parallel source
lists for individual targets.

## Git Commit Messages

```
<type>(<scope>): <subject>

<body>

<footer>
```

**Types:**
- `feat`: New feature
- `fix`: Bug fix
- `docs`: Documentation
- `style`: Code style (formatting, no logic change)
- `refactor`: Code refactoring
- `test`: Adding tests
- `chore`: Maintenance

**Example:**
```
feat(lexer): add support for octal number literals

Implement tokenization of octal numbers with 0o prefix.
Follows the same pattern as hex and binary literals.

Closes #42
```

## Code Review Checklist

Before submitting code:

- [ ] Code follows naming conventions
- [ ] Functions are documented
- [ ] No compiler warnings
- [ ] Tests pass
- [ ] Memory is properly managed
- [ ] Error cases are handled
- [ ] Code is formatted consistently

## Tools

### Recommended Editor Settings

**.editorconfig:**
```ini
root = true

[*]
indent_style = space
indent_size = 4
end_of_line = lf
charset = utf-8
trim_trailing_whitespace = true
insert_final_newline = true

[*.md]
trim_trailing_whitespace = false

[Makefile]
indent_style = tab
```

### Compiler Warnings

Always compile with warnings enabled:

```bash
# Recommended flags
-Wall -Wextra -Wpedantic -Werror

# Additional useful warnings
-Wshadow -Wconversion -Wformat=2
```

## Summary

Key principles:
1. **Consistency** - Follow existing patterns in the codebase
2. **Clarity** - Write self-documenting code
3. **Simplicity** - Prefer simple solutions
4. **Safety** - Check errors, validate inputs
5. **Testability** - Write testable code

When in doubt, look at existing code in the project for guidance.
