# VJLanguage Parser Error Messages

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document catalogs all parser error messages, their causes, and how to fix them.

## Table of Contents

- [Syntax Errors](#syntax-errors)
  - [Missing Tokens](#missing-tokens)
  - [Unexpected Tokens](#unexpected-tokens)
  - [Expression Errors](#expression-errors)
- [Context Errors](#context-errors)
  - [Control Flow Errors](#control-flow-errors)
  - [Scope Errors](error-messages.md) (retained section unavailable: `scope-errors`)
- [Declaration Errors](#declaration-errors)
  - [Variable Declaration](#variable-declaration)
  - [Function Declaration](#function-declaration)
  - [Lambda Expression](#lambda-expression)
- [Common Mistakes](#common-mistakes)
  - [Confused Tokens](#confused-tokens)
  - [Keyword Typos](#keyword-typos)
- [Error Recovery](#error-recovery)

---

## Syntax Errors

### Missing Tokens

#### `Expected ')' after expression`
**Cause:** Unclosed parenthesis in an expression.

```vj
// ❌ Wrong
let x = (1 + 2
let y = foo(a, b

// ✅ Correct
let x = (1 + 2)
let y = foo(a, b)
```

#### `Expected ')' after if condition`
**Cause:** Missing closing parenthesis after if/while condition when parentheses are used.

```vj
// ❌ Wrong
if (x > 0 {
    print(x)
}

// ✅ Correct
if (x > 0) {
    print(x)
}

// ✅ Also valid (parentheses optional)
if x > 0 {
    print(x)
}
```

#### `Expected ')' after while condition`
**Cause:** Same as above but for while loops.

```vj
// ❌ Wrong
while (i < 10 {
    i = i + 1
}

// ✅ Correct
while (i < 10) {
    i = i + 1
}
```

#### `Expected ')' after arguments`
**Cause:** Function call has unclosed parentheses.

```vj
// ❌ Wrong
foo(1, 2, 3

// ✅ Correct
foo(1, 2, 3)
```

#### `Expected ')' after for clauses`
**Cause:** For loop clauses are not properly closed.

```vj
// ❌ Wrong
for (let i = 0; i < 10; i = i + 1 {
}

// ✅ Correct
for (let i = 0; i < 10; i = i + 1) {
}
```

#### `Expected ')' after lambda parameters`
**Cause:** Lambda parameter list not closed.

```vj
// ❌ Wrong
let f = (x, y => x + y

// ✅ Correct
let f = (x, y) => x + y
```

#### `Expected '}' after block`
**Cause:** Block statement (if, while, for, function) is missing closing brace.

```vj
// ❌ Wrong
func foo() {
    return 42

// ✅ Correct  
func foo() {
    return 42
}
```

#### `Expected ']' after array elements`
**Cause:** Array literal has unclosed bracket.

```vj
// ❌ Wrong
let arr = [1, 2, 3

// ✅ Correct
let arr = [1, 2, 3]
```

#### `Expected ']' after index`
**Cause:** Array index expression is not closed.

```vj
// ❌ Wrong
let x = arr[0

// ✅ Correct
let x = arr[0]
```

#### `Expected ';' after for initializer`
**Cause:** Missing semicolon between for loop clauses.

```vj
// ❌ Wrong
for (let i = 0 i < 10; i = i + 1) {}

// ✅ Correct
for (let i = 0; i < 10; i = i + 1) {}
```

#### `Expected ';' after for condition`
**Cause:** Missing semicolon after the condition in for loop.

```vj
// ❌ Wrong
for (let i = 0; i < 10 i = i + 1) {}

// ✅ Correct
for (let i = 0; i < 10; i = i + 1) {}
```

#### `Expected ':' in ternary expression`
**Cause:** Ternary operator missing colon between then/else branches.

```vj
// ❌ Wrong
let x = cond ? 1 2

// ✅ Correct
let x = cond ? 1 : 2
```

---

### Unexpected Tokens

#### `Expected expression`
**Cause:** Parser expected a value, variable, or operation but found something else.

```vj
// ❌ Wrong
let x =           // Nothing after =
let y = + 3       // + without left operand (not unary)

// ✅ Correct
let x = 42
let y = +3        // Unary + is OK
```

#### `Expected expression inside parentheses or '=>' for lambda`
**Cause:** Empty parentheses that aren't followed by `=>` (lambda arrow).

```vj
// ❌ Wrong
let x = () + 1    // () not followed by =>

// ✅ Correct
let x = () => 1   // Lambda with no params
let y = (1 + 2)   // Grouped expression
```

---

### Expression Errors

#### `Expected member name after '.'`
**Cause:** Member access operator without an identifier following.

```vj
// ❌ Wrong
let x = obj.
let y = obj.123

// ✅ Correct
let x = obj.field
let y = obj.method()
```

---

## Context Errors

### Control Flow Errors

#### `Cannot use 'return' outside of a function`
**Cause:** `return` statement at the top level or outside any function.

```vj
// ❌ Wrong
return 42         // At top level

// ✅ Correct
func foo() {
    return 42     // Inside function
}

// ✅ Lambdas count as functions
let f = () => { return 42 }
```

#### `Cannot use 'break' outside of a loop`
**Cause:** `break` statement not inside a `while` or `for` loop.

```vj
// ❌ Wrong
break             // At top level

func foo() {
    break         // Inside function but not in loop
}

// ✅ Correct
while true {
    break         // Inside loop
}

for (let i = 0; i < 10; i = i + 1) {
    if i == 5 {
        break     // Inside nested if, but within for loop
    }
}
```

#### `Cannot use 'continue' outside of a loop`
**Cause:** `continue` statement not inside a `while` or `for` loop.

```vj
// ❌ Wrong
continue          // At top level

// ✅ Correct
for (let i = 0; i < 10; i = i + 1) {
    if i == 5 {
        continue  // Skip iteration
    }
    print(i)
}
```

---

## Declaration Errors

### Variable Declaration

#### `Expected variable name`
**Cause:** `let`, `mut`, or `const` not followed by an identifier.

```vj
// ❌ Wrong
let = 42
let 123 = 42
let if = 42       // 'if' is a keyword

// ✅ Correct
let x = 42
let myVar = 42
```

### Function Declaration

#### `Expected function name`
**Cause:** `func` keyword not followed by an identifier.

```vj
// ❌ Wrong
func () {}
func 123() {}

// ✅ Correct
func myFunction() {}
```

#### `Expected '(' after function name`
**Cause:** Function name not followed by parameter list.

```vj
// ❌ Wrong
func foo {}
func bar x, y {}

// ✅ Correct
func foo() {}
func bar(x, y) {}
```

#### `Expected parameter name`
**Cause:** Function parameter is not an identifier.

```vj
// ❌ Wrong
func foo(123) {}
func bar(let) {}

// ✅ Correct
func foo(x) {}
func bar(x, y, z) {}
```

#### `Expected ')' after parameters`
**Cause:** Function parameter list not closed.

```vj
// ❌ Wrong
func foo(a, b {
    return a + b
}

// ✅ Correct
func foo(a, b) {
    return a + b
}
```

#### `Expected '{' before function body`
**Cause:** Function declaration without a body block.

```vj
// ❌ Wrong
func foo() return 42

// ✅ Correct
func foo() {
    return 42
}
```

#### `Expected return type`
**Cause:** Arrow `->` for return type not followed by type name.

```vj
// ❌ Wrong
func foo() -> {
    return 42
}

// ✅ Correct
func foo() -> int {
    return 42
}
```

#### `Expected type name`
**Cause:** Type annotation colon not followed by type name.

```vj
// ❌ Wrong
func foo(x: ) {}
let y: = 42

// ✅ Correct
func foo(x: int) {}
let y: int = 42
```

### Lambda Expression

#### `Expected '=>' after lambda parameters`
**Cause:** Lambda parameters not followed by arrow.

```vj
// ❌ Wrong
let f = (x, y) x + y

// ✅ Correct
let f = (x, y) => x + y
```

#### `Invalid lambda parameter syntax`
**Cause:** Lambda parameters contain non-identifier expressions.

```vj
// ❌ Wrong
let f = (1 + 2) => 42
let g = (x * y) => 42

// ✅ Correct
let f = (x) => 42
let g = (x, y) => x * y
```

---

## Common Mistakes

### Confused Tokens

The parser recognizes commonly confused tokens and provides helpful suggestions.

| Found | Expected | Suggestion |
|-------|----------|------------|
| `=` | `==` | Use `==` for comparison, `=` for assignment |
| `==` | `=` | Use `=` for assignment, `==` for comparison |
| `&&` | `&` | Use `&&` for logical AND, `&` for bitwise AND |
| `\|\|` | `\|` | Use `\|\|` for logical OR, `\|` for bitwise OR |
| `{` | `(` | Use `(` for function calls, `{` for blocks |
| `(` | `{` | Use `{` for blocks, `(` for function calls |
| `[` | `(` | Use `(` for function calls, `[` for array indexing |
| `:` | `;` | Use `;` to end statements, `:` for type annotations |
| `.` | `,` | Use `,` to separate items, `.` for member access |

### Keyword Typos

The parser recognizes common misspellings and suggests corrections.

| Typo | Correction |
|------|------------|
| `function`, `fun`, `fn`, `def` | `func` |
| `var`, `val`, `auto` | `let` |
| `mutable` | `mut` |
| `constant` | `const` |
| `elseif`, `elsif`, `else if` | `elif` |
| `whlie`, `wihle` | `while` |
| `retrun`, `reutrn`, `retrn` | `return` |
| `True`, `TRUE` | `true` |
| `False`, `FALSE` | `false` |
| `None`, `nil`, `NULL` | `null` |

---

## Error Recovery

The VJLanguage parser uses **panic mode** error recovery to continue parsing after errors, allowing it to report multiple errors in a single pass.

### Recovery Strategy

1. **Synchronization Points:** After encountering an error, the parser skips tokens until it finds:
   - A semicolon (`;`)
   - A newline (significant whitespace)
   - A statement-starting keyword (`func`, `let`, `mut`, `const`, `if`, `while`, `for`, `return`, `struct`)

2. **Multiple Error Reporting:** The parser can report up to **16 errors** (configurable) before stopping.

3. **Graceful Degradation:** Even with errors, the parser produces a partial AST containing successfully parsed constructs.

### Example

```vj
let x =           // Error: missing expression
let y = 42        // Still parsed correctly
let z = 1 +       // Error: missing right operand  
let w = 100       // Still parsed correctly
```

The parser will report 2 errors but still successfully parse `y = 42` and `w = 100`.

---

## Error Message Format

Error messages include:

1. **Location:** File, line, and column number
2. **Message:** Description of the error
3. **Hint:** Suggestion for how to fix the error (when available)

Example output:
```
error: main.vj:5:10: Expected ')' after expression
  |
5 |   let x = (1 + 2
  |          ^
  = hint: Check that all '(' have matching ')'
```

---

## Configuration

Error behavior can be configured via `ParserConfig`:

| Option | Description | Default |
|--------|-------------|---------|
| `max_errors` | Maximum errors before stopping | 16 |
| `suggestions_enabled` | Show fix suggestions | true |
| `implicit_semicolons` | Allow newlines as terminators | true |

See the parser source in `src/parser/` for configuration details.

---

## See Also

- [Grammar Specification](../design/grammar.md)
- [Parser Architecture](../design/architecture.md)
- [Testing Guide](testing-guide.md)
