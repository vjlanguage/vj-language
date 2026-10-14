# Error Message Guidelines

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document describes the principles and patterns for writing clear, helpful error messages in the VJ Language compiler.

## Table of Contents

- [Philosophy](#philosophy)
- [Error Message Structure](#error-message-structure)
- [Writing Guidelines](#writing-guidelines)
- [Error Categories](#error-categories)
- [Examples](#examples)
- [Localization](#localization)
- [Implementation](#implementation)

---

## Philosophy

### Core Principles

1. **User-Focused**: Messages should help users fix problems, not just report them
2. **Clear**: Use simple, direct language
3. **Actionable**: Provide specific guidance on how to fix the issue
4. **Contextual**: Show relevant code and location
5. **Complete**: Include all information needed to understand the problem

### The Good Error Message Test

A good error message answers:
1. **What** went wrong?
2. **Where** did it go wrong?
3. **Why** did it go wrong?
4. **How** can it be fixed?

---

## Error Message Structure

### Standard Format

```
error[E0001]: <brief description>
  --> <file>:<line>:<column>
   |
42 | let x: int = "hello";
   |              ^^^^^^^ <pointer to problem>
   |
   = note: <additional context>
   = help: <how to fix>
```

### Components

| Component | Purpose | Required |
|-----------|---------|----------|
| Error code | Unique identifier for lookup | Yes |
| Brief description | What went wrong | Yes |
| Location | File, line, column | Yes |
| Code snippet | Visual context | Yes |
| Pointer | Exact location | Yes |
| Note | Additional context | Optional |
| Help | How to fix | Recommended |

### Example

```
error[E0308]: mismatched types
  --> src/main.vj:42:15
   |
42 | let x: i32 = "hello";
   |        ---   ^^^^^^^ expected `i32`, found `str`
   |        |
   |        expected due to this
   |
   = note: cannot assign a string to an integer variable
   = help: try converting the string to an integer:
           let x: i32 = "42".parse()?;
```

---

## Writing Guidelines

### Language Style

#### Do

- Use simple, direct language
- Use active voice
- Be specific about the problem
- Provide concrete examples
- Use consistent terminology

#### Don't

- Use jargon without explanation
- Blame the user
- Be vague or generic
- Use abbreviations
- Be condescending

### Examples of Good vs Bad

```
❌ Bad:  "syntax error"
✅ Good: "expected `;` after statement"

❌ Bad:  "type error"
✅ Good: "cannot multiply `str` by `i32`"

❌ Bad:  "invalid token"
✅ Good: "declaration decorators are not supported; `@name(...)` is a macro call"

❌ Bad:  "undefined symbol"
✅ Good: "cannot find value `user_name` in this scope
         help: a local variable with a similar name exists: `userName`"
```

### Terminology

Use consistent terms throughout:

| Use | Instead of |
|-----|------------|
| expected | wanted, required |
| found | got, received |
| cannot | can't, unable to |
| this | current, the |
| variable | var, identifier |
| function | func, method |
| type | kind, sort |

### Punctuation

- End brief descriptions with no punctuation
- End notes and help text with periods
- Use backticks for code: \`variable_name\`
- Use single quotes for values: 'hello'

---

## Error Categories

### Syntax Errors (E01xx)

Errors in the structure of the code.

```
error[E0101]: expected `;` after statement
  --> src/main.vj:10:20
   |
10 | let x = 42
   |                   ^ expected `;`
   |
   = help: add a semicolon at the end of the statement
```

### Type Errors (E02xx)

Errors in type compatibility.

```
error[E0201]: mismatched types
  --> src/main.vj:15:10
   |
15 | let y: bool = 42;
   |        ----   ^^ expected `bool`, found `i32`
   |        |
   |        expected due to this type annotation
   |
   = help: consider using a comparison: `42 != 0`
```

### Name Resolution Errors (E03xx)

Errors finding names in scope.

```
error[E0301]: cannot find value `user` in this scope
  --> src/main.vj:20:5
   |
20 |     user.name
   |     ^^^^ not found in this scope
   |
   = help: a local variable with a similar name exists: `users`
```

### Lifetime/Borrow Errors (E04xx)

Memory safety errors.

```
error[E0401]: cannot borrow `data` as mutable because it is already borrowed
  --> src/main.vj:25:10
   |
23 | let ref1 = &data;
   |            ----- immutable borrow occurs here
24 | 
25 | let ref2 = &mut data;
   |            ^^^^^^^^^ mutable borrow occurs here
26 |
27 | print(ref1);
   |       ---- immutable borrow later used here
   |
   = help: consider cloning the data or restructuring to avoid simultaneous borrows
```

### Semantic Errors (E05xx)

Other semantic issues.

```
error[E0501]: unreachable code
  --> src/main.vj:30:5
   |
28 |     return 42;
   |     --------- any code following this expression is unreachable
29 |
30 |     print("hello");
   |     ^^^^^^^^^^^^^^ unreachable statement
   |
   = note: this warning is treated as an error
```

---

## Examples

### Complete Error Examples

#### Missing Function Argument

```
error[E0107]: this function takes 2 arguments but 1 argument was supplied
  --> src/main.vj:45:5
   |
45 |     add(5)
   |     ^^^ - an argument is missing
   |
note: function defined here
  --> src/lib.vj:10:1
   |
10 | fn add(a: i32, b: i32) -> i32 {
   |    ^^^  ------  ------
   |
   = help: provide the missing argument:
           add(5, <second_argument>)
```

#### Invalid Operator

```
error[E0205]: cannot apply binary operator `+` to types `str` and `i32`
  --> src/main.vj:50:15
   |
50 |     let x = "hello" + 42;
   |             ------- ^ -- i32
   |             |       |
   |             |       `+` cannot be used here
   |             str
   |
   = note: the `+` operator is not defined for `str` and `i32`
   = help: convert the integer to a string:
           let x = "hello" + 42.to_string();
```

#### Unused Variable

```
warning[W0101]: unused variable: `result`
  --> src/main.vj:55:9
   |
55 |     let result = calculate();
   |         ^^^^^^ help: if this is intentional, prefix with underscore: `_result`
   |
   = note: `#[warn(unused_variables)]` on by default
```

#### Infinite Loop Detection

```
warning[W0201]: infinite loop detected
  --> src/main.vj:60:5
   |
60 |     while true {
   |     ^^^^^
61 |         count += 1;
62 |     }
   |
   = note: this loop will run forever
   = help: add a break condition or use `loop` for intentional infinite loops
```

---

## Localization

### Message IDs

Each message has a stable ID for translation:

```c
// Error message definitions
typedef struct {
    const char *id;      // "E0308"
    const char *key;     // "err.type.mismatch"
    const char *format;  // Template with placeholders
} ErrorMessage;

static ErrorMessage messages[] = {
    {"E0308", "err.type.mismatch", 
     "mismatched types: expected `{expected}`, found `{found}`"},
    {"E0301", "err.name.not_found",
     "cannot find value `{name}` in this scope"},
    // ...
};
```

### Translation Files

`locales/en.json`:
```json
{
  "err.type.mismatch": "mismatched types: expected `{expected}`, found `{found}`",
  "err.name.not_found": "cannot find value `{name}` in this scope",
  "help.similar_name": "a local variable with a similar name exists: `{suggestion}`"
}
```

`locales/zh.json`:
```json
{
  "err.type.mismatch": "Type mismatch: expected `{expected}`, found `{found}`",
  "err.name.not_found": "Value `{name}` was not found in this scope",
  "help.similar_name": "A local variable with a similar name exists: `{suggestion}`"
}
```

---

## Implementation

### Error Struct

```c
typedef struct Error {
    ErrorCode code;           // E0308
    ErrorLevel level;         // ERROR, WARNING, NOTE
    const char *message;      // Brief description
    SourceSpan primary_span;  // Main error location
    SourceSpan *labels;       // Additional labeled spans
    size_t label_count;
    const char **notes;       // Additional notes
    size_t note_count;
    const char **helps;       // Help suggestions
    size_t help_count;
    struct Error *related;    // Related errors
} Error;
```

### Error Builder API

```c
Error *error_create(ErrorCode code, SourceSpan span) {
    Error *err = arena_alloc(arena, sizeof(Error));
    err->code = code;
    err->primary_span = span;
    return err;
}

Error *error_with_message(Error *err, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    err->message = vformat(fmt, args);
    va_end(args);
    return err;
}

Error *error_with_label(Error *err, SourceSpan span, const char *label) {
    // Add labeled span
    return err;
}

Error *error_with_note(Error *err, const char *note) {
    // Add note
    return err;
}

Error *error_with_help(Error *err, const char *help) {
    // Add help suggestion
    return err;
}

// Usage
Error *err = error_create(E0308, span)
    ->with_message("mismatched types")
    ->with_label(type_span, "expected due to this")
    ->with_label(value_span, "expected `%s`, found `%s`", expected, found)
    ->with_help("try converting the value: %s", suggestion);
```

### Error Emission

```c
void emit_error(ErrorContext *ctx, Error *err) {
    // Format and output the error
    fprintf(stderr, "%s[%s]: %s\n",
            level_to_string(err->level),
            error_code_to_string(err->code),
            err->message);
    
    // Print source location and snippet
    print_source_snippet(ctx, err->primary_span);
    
    // Print labels
    for (size_t i = 0; i < err->label_count; i++) {
        print_label(ctx, &err->labels[i]);
    }
    
    // Print notes and helps
    for (size_t i = 0; i < err->note_count; i++) {
        fprintf(stderr, "   = note: %s\n", err->notes[i]);
    }
    for (size_t i = 0; i < err->help_count; i++) {
        fprintf(stderr, "   = help: %s\n", err->helps[i]);
    }
}
```

---

## Quality Checklist

When adding or reviewing error messages:

- [ ] Message clearly states what went wrong
- [ ] Location is precise (line, column, span)
- [ ] Code snippet is relevant and minimal
- [ ] Pointer/underline highlights the exact problem
- [ ] Note provides additional context if needed
- [ ] Help suggests how to fix the issue
- [ ] Terminology is consistent with other messages
- [ ] Message is tested with real code examples

---

*Last updated: January 2026*
