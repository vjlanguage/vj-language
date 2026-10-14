# VJ Language Coding Standards

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document establishes coding standards for repository implementation code (C/C++/C++20 and build tooling).
For user-facing VJ source code, follow [vj-style-guide.md](vj-style-guide.md).

## Table of Contents

- [General Principles](#general-principles)
- [C Code Standards](#c-code-standards)
- [VJ Code Standards](#vj-code-standards)
- [File Organization](#file-organization)
- [Documentation Standards](#documentation-standards)
- [Testing Standards](#testing-standards)
- [Git Standards](#git-standards)
- [Review Checklist](#review-checklist)

---

## General Principles

### Core Values

1. **Readability**: Code is read more often than written. Prioritize clarity.
2. **Simplicity**: Prefer simple solutions over clever ones.
3. **Consistency**: Follow established patterns throughout the codebase.
4. **Correctness**: Code must be correct before being fast.
5. **Maintainability**: Write code that others can understand and modify.

### Design Philosophy

- **Fail fast**: Detect errors early and report them clearly.
- **Explicit over implicit**: Make behavior obvious, not magical.
- **Composition over inheritance**: Prefer modular, composable designs.
- **Minimize dependencies**: Reduce coupling between components.

---

## C Code Standards

### Formatting

#### Indentation
- Use **4 spaces** for indentation (no tabs).
- Continuation lines should be indented by 4 additional spaces.

```c
// Good
void function_with_long_signature(
    int first_parameter,
    int second_parameter,
    int third_parameter) {
    // body
}

// Bad - using tabs or inconsistent indentation
void function() {
	int x;  // tab indentation
}
```

#### Line Length
- Maximum line length: **100 characters**.
- Break long lines at logical points.

#### Braces
- Opening braces on the same line as the statement.
- Closing braces on their own line.
- Always use braces, even for single-statement blocks.

```c
// Good
if (condition) {
    do_something();
}

// Bad - missing braces
if (condition)
    do_something();

// Bad - brace on new line
if (condition)
{
    do_something();
}
```

#### Spacing
- One space after keywords (`if`, `while`, `for`, `switch`).
- No space between function name and parenthesis.
- One space around binary operators.
- No trailing whitespace.

```c
// Good
if (x > 0) {
    result = a + b;
    call_function(x, y);
}

// Bad
if(x>0){
    result=a+b;
    call_function (x,y);
}
```

### Naming Conventions

| Element | Convention | Example |
|---------|------------|---------|
| Functions | snake_case | `parse_expression()` |
| Variables | snake_case | `token_count` |
| Constants | UPPER_SNAKE_CASE | `MAX_BUFFER_SIZE` |
| Macros | UPPER_SNAKE_CASE | `VJ_ASSERT()` |
| Types/Structs | PascalCase | `ASTNode`, `TokenType` |
| Enums | PascalCase + UPPER values | `enum TokenType { TOKEN_PLUS }` |
| File names | snake_case | `ast_builder.c` |

#### Naming Guidelines

- Names should be descriptive and unambiguous.
- Avoid abbreviations unless universally understood.
- Use verb phrases for functions (`get_value`, `set_property`, `is_valid`).
- Use noun phrases for variables and types.
- Prefix getters with `get_`, setters with `set_`, predicates with `is_` or `has_`.

```c
// Good
int token_count;
bool is_valid_identifier(const char* name);
ASTNode* parse_expression(Parser* parser);

// Bad
int tc;  // unclear abbreviation
bool valid(const char* n);  // not descriptive
ASTNode* expr(Parser* p);  // too short
```

### Header Files

#### Include Guards
Use `#ifndef` guards with consistent naming:

```c
#ifndef VJ_MODULE_NAME_H
#define VJ_MODULE_NAME_H

#ifdef __cplusplus
extern "C" {
#endif

// declarations

#ifdef __cplusplus
}
#endif

#endif // VJ_MODULE_NAME_H
```

#### Include Order
1. Corresponding header (for .c files)
2. Standard library headers
3. System headers
4. Project headers

```c
// parser.c
#include "vj/llstar_parser.hpp"      // Corresponding header first

#include <stddef.h>          // Standard library
#include <stdbool.h>

#include "vj/lexer.hpp"        // Project headers
#include "vj/ast.hpp"
#include "vj/semantic_error.hpp"
```

### Memory Management

#### Arena Allocation
- Prefer arena allocation for AST and temporary allocations.
- Clearly document ownership and lifetime.

```c
// Good - using arena
Arena* arena = arena_create(1024 * 1024);
ASTNode* node = arena_alloc(arena, sizeof(ASTNode));
// ... use node ...
arena_destroy(arena);  // All allocations freed

// When using malloc, always check
void* ptr = malloc(size);
if (!ptr) {
    return VJ_ERROR_OUT_OF_MEMORY;
}
```

#### Resource Management
- Initialize pointers to NULL.
- Check allocations for NULL.
- Free resources in reverse order of allocation.
- Use defer patterns or goto cleanup for error handling.

```c
VJResult process_file(const char* path) {
    FILE* file = NULL;
    char* buffer = NULL;
    VJResult result = VJ_SUCCESS;
    
    file = fopen(path, "r");
    if (!file) {
        result = VJ_ERROR_FILE_NOT_FOUND;
        goto cleanup;
    }
    
    buffer = malloc(BUFFER_SIZE);
    if (!buffer) {
        result = VJ_ERROR_OUT_OF_MEMORY;
        goto cleanup;
    }
    
    // ... process file ...
    
cleanup:
    free(buffer);
    if (file) fclose(file);
    return result;
}
```

### Error Handling

#### Return Codes
- Use `VJResult` enum for error codes.
- Check return values of all fallible operations.
- Provide context in error messages.

```c
VJResult parse_file(Parser* parser, const char* path) {
    VJResult result = lexer_tokenize(parser->lexer, path);
    if (result != VJ_SUCCESS) {
        error_context_add(parser->errors,
            "Failed to tokenize file: %s", path);
        return result;
    }
    
    // Continue parsing...
    return VJ_SUCCESS;
}
```

#### Error Messages
- Include file name and line number when available.
- Explain what went wrong.
- Suggest how to fix the issue when possible.

```c
error_report(ctx, ERROR_TYPE_MISMATCH,
    "%s:%d:%d: Type mismatch: expected '%s', got '%s'\n"
    "  Hint: Consider using an explicit cast",
    file, line, column, expected_type, actual_type);
```

### Comments

#### When to Comment
- **Do**: Explain why, not what.
- **Do**: Document public APIs.
- **Do**: Explain complex algorithms.
- **Don't**: State the obvious.
- **Don't**: Leave commented-out code.

```c
// Good - explains why
// Use insertion sort for small arrays (< 16 elements) as it's faster
// than quicksort due to lower overhead
if (count < 16) {
    insertion_sort(arr, count);
} else {
    quicksort(arr, count);
}

// Bad - states the obvious
// Increment i by 1
i++;
```

#### Documentation Comments
Use Doxygen-style comments for public APIs:

```c
/**
 * @brief Parse an expression from the token stream.
 * 
 * Parses a complete expression following VJ's operator precedence
 * rules. Handles binary operators, unary operators, and function calls.
 * 
 * @param parser The parser context.
 * @param min_prec Minimum precedence for operator binding.
 * @return Parsed AST node, or NULL on error.
 * 
 * @note Errors are reported via parser->errors.
 * @see parse_primary, parse_binary
 */
ASTNode* parse_expression(Parser* parser, int min_prec);
```

---

## VJ Code Standards

These conventions apply to VJ language surface examples, snippets, and stdlib entrypoints.

### Formatting

#### Indentation
- Use **4 spaces** for indentation.
- Align continuation lines with opening delimiter or indent by 4.

```vj
// Good
let result = some_function(
    first_argument,
    second_argument,
    third_argument
)

// Good - aligned
let result = some_function(first_argument,
                           second_argument,
                           third_argument)
```

#### Braces
- Opening brace on same line.
- Closing brace on its own line.

```vj
// Good
fn calculate(x: int, y: int) -> int {
    if x > y {
        x - y
    } else {
        y - x
    }
}
```

### Naming Conventions

| Element | Convention | Example |
|---------|------------|---------|
| Functions | lowerCamelCase | `calculateTotal()` |
| Variables | lowerCamelCase | `userCount` |
| Constants | UPPER_SNAKE_CASE | `MAX_CONNECTIONS` |
| Types/Structs | PascalCase | `UserAccount` |
| Modules | lowerCamelCase | `httpClient` |
| Type parameters | Single uppercase | `T`, `K`, `V` |

### Best Practices

#### Prefer Immutability
```vj
// Good - immutable by default
let x = 42

// Only use mut when necessary
let mut counter = 0
counter += 1
```

#### Use Type Inference Wisely
```vj
// Good - type is obvious
let name = "Alice"
let count = 42

// Good - type annotation adds clarity
let config: ServerConfig = load_config()

// Bad - unnecessary annotation
let x: int = 42
```

#### Handle Errors Explicitly
```vj
// Good - handle the error
match read_file(path) {
    Result::Ok(content) => process(content),
    Result::Err(e) => log_error(e)
}

// Good - propagate with ?
fn load_data() -> Result<Data, Error> {
    let content = read_file(path)?
    parse_data(content)
}
```

---

## File Organization

### Directory Structure

```
vj-language/
├── include/vj/          # Public headers
│   ├── vj.h             # Main header
│   └── *.h              # Component headers
├── src/                 # Implementation
│   ├── lexer/           # Lexer
│   ├── parser/          # Parser
│   ├── semantic/        # Semantic analysis
│   ├── ir/              # IR generation
│   ├── codegen/         # Code generation
│   ├── vm/              # Virtual machine
│   ├── runtime/         # Runtime support
│   └── stdlib/          # Standard library
├── tests/               # Test files
│   ├── lexer/
│   ├── parser/
│   └── ...
├── docs/                # Documentation
├── examples/            # Example programs
└── benchmarks/          # Performance tests
```

### File Naming

- Source files: `component_name.c`
- Header files: `component_name.h`
- Test files: `test_component.c`
- One primary type/concept per file

---

## Documentation Standards

### README Files
Every directory should have a README explaining:
- Purpose of the directory
- Key files and their roles
- How to use the components

### API Documentation
- All public functions must have Doxygen comments.
- Include parameter descriptions and return values.
- Document error conditions and side effects.

### Code Examples
- Include working examples for all public APIs.
- Test examples to ensure they work.
- Keep examples minimal but complete.

---

## Testing Standards

### Test Organization
- One test file per component.
- Test functions named `test_<feature>_<scenario>`.
- Group related tests together.

### Test Coverage
- Minimum 85% line coverage.
- 100% coverage for critical paths.
- Test both success and error cases.

### Test Quality
```c
TEST(test_parser_handles_empty_input) {
    // Arrange
    Parser* parser = parser_create();
    const char* input = "";
    
    // Act
    ASTNode* result = parser_parse(parser, input);
    
    // Assert
    ASSERT_NULL(result);
    ASSERT(parser_has_error(parser));
    
    // Cleanup
    parser_destroy(parser);
}
```

---

## Git Standards

### Commit Messages

Follow conventional commits:

```
<type>(<scope>): <subject>

<body>

<footer>
```

**Types:**
- `feat`: New feature
- `fix`: Bug fix
- `docs`: Documentation
- `style`: Formatting (no code change)
- `refactor`: Code restructuring
- `test`: Adding tests
- `chore`: Maintenance

**Examples:**
```
feat(parser): add support for pattern matching

Implement pattern matching syntax including:
- Match expressions
- Pattern guards
- Destructuring binds

Closes #123
```

### Branch Naming

- `main`: Stable release branch
- `develop`: Development branch
- `feature/<name>`: New features
- `fix/<issue>`: Bug fixes
- `docs/<topic>`: Documentation updates

---

## Review Checklist

Before submitting code for review, verify:

### Code Quality
- [ ] Follows naming conventions
- [ ] Proper indentation and formatting
- [ ] No commented-out code
- [ ] No debug print statements
- [ ] No hardcoded values (use constants)

### Documentation
- [ ] Public APIs documented
- [ ] Complex logic explained
- [ ] README updated if needed

### Testing
- [ ] Tests added for new features
- [ ] All tests pass
- [ ] Edge cases covered
- [ ] Error cases tested

### Safety
- [ ] Memory properly managed
- [ ] Error conditions handled
- [ ] No resource leaks
- [ ] Input validated

### Performance
- [ ] No obvious inefficiencies
- [ ] Appropriate data structures used
- [ ] Allocations minimized in hot paths

---

## Enforcement

### Automated Tools
- **clang-format**: Enforces formatting
- **clang-tidy**: Static analysis
- **cppcheck**: Additional checks
- **CI pipeline**: Runs all checks on PR

### Manual Review
All code changes require review by at least one maintainer who will verify adherence to these standards.

---

## Updates

These standards are living documents. Propose changes via pull request with rationale for the change.

*Last updated: January 2026*
