# VJ Compiler Error Documentation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This comprehensive guide explains every error and warning you may encounter when using the VJ compiler, with detailed explanations and solutions.

## Table of Contents

- [Understanding VJ Errors](#understanding-vj-errors)
- [Syntax Errors](#syntax-errors)
- [Type Errors](#type-errors)
- [Name Resolution Errors](#name-resolution-errors)
- [Lifetime Errors](#lifetime-errors)
- [Semantic Errors](#semantic-errors)
- [Module Errors](#module-errors)
- [Common Warnings](#common-warnings)
- [Getting Help](#getting-help)

---

## Understanding VJ Errors

### Error Format

VJ errors follow a consistent format:

```
error[CODE]: Short description
  --> file:line:column
   |
XX | source code line
   |        ^^^^^ explanation of what's wrong
   |
   = note: additional context
   = help: suggestion to fix
```

### Error Code Categories

| Prefix | Category | Description |
|--------|----------|-------------|
| E01xx | Syntax | Parsing and lexical errors |
| E02xx | Types | Type checking errors |
| E03xx | Names | Undefined or duplicate names |
| E04xx | Lifetimes | Borrow and ownership errors |
| E05xx | Semantic | Logic and semantic errors |
| E06xx | Modules | Import and module errors |
| E07xx | Patterns | Pattern matching errors |
| E08xx | Concurrency | Thread safety errors |
| W0xxx | Warnings | Non-critical issues |

### Using `vj explain`

Get detailed explanations for any error code:

```bash
vj explain E0308
```

---

## Syntax Errors

### E0101: Expected Token

**What it means:** The parser expected a specific token but found something else.

**Example:**
```vj
let x = 42
```

**Error:**
```
error[E0101]: expected `;`
  --> main.vj:1:11
   |
 1 | let x = 42
   |           ^ expected `;` after this
```

**Solution:** Add the missing semicolon:
```vj
let x = 42;
```

---

### E0103: Unclosed Delimiter

**What it means:** You opened a bracket, brace, or parenthesis but didn't close it.

**Example:**
```vj
fn main() {
    if condition {
        do_something();
    // missing closing brace
}
```

**Error:**
```
error[E0103]: unclosed delimiter
  --> main.vj:2:18
   |
 1 | fn main() {
   |           - this opening brace...
 2 |     if condition {
   |                  ^ ...was not closed before this brace
```

**Solution:** Add the missing closing brace:
```vj
fn main() {
    if condition {
        do_something();
    }
}
```

---

### E0106: Unterminated String

**What it means:** You started a string literal but didn't close it.

**Example:**
```vj
let message = "Hello, world!
print(message);
```

**Error:**
```
error[E0106]: unterminated string literal
  --> main.vj:1:15
   |
 1 | let message = "Hello, world!
   |               ^ string starts here but is not terminated
```

**Solution:** Close the string with a matching quote:
```vj
let message = "Hello, world!";
```

For multi-line strings, use triple quotes:
```vj
let message = """
    Hello,
    world!
    """;
```

---

## Type Errors

### E0201: Type Mismatch

**What it means:** An expression has a different type than expected.

**Example:**
```vj
fn get_count() -> i32 {
    return "five";
}
```

**Error:**
```
error[E0201]: mismatched types
  --> main.vj:2:12
   |
 1 | fn get_count() -> i32 {
   |                   --- expected `i32` because of return type
 2 |     return "five";
   |            ^^^^^^ expected `i32`, found `str`
```

**Solution:** Return the correct type:
```vj
fn get_count() -> i32 {
    return 5;
}
```

Or change the return type:
```vj
fn get_count() -> str {
    return "five";
}
```

---

### E0202: Cannot Infer Type

**What it means:** The compiler cannot determine a type automatically.

**Example:**
```vj
let items = [];  // Empty - what type?
```

**Error:**
```
error[E0202]: cannot infer type for empty collection
  --> main.vj:1:13
   |
 1 | let items = [];
   |             ^^ type cannot be inferred
   |
   = help: add a type annotation: `let items: Vec<T> = [];`
```

**Solution:** Add an explicit type annotation:
```vj
let items: Vec<i32> = [];
```

---

### E0204: Binary Operator Type Error

**What it means:** The operator doesn't work with the given types.

**Example:**
```vj
let result = "hello" + 5;
```

**Error:**
```
error[E0204]: cannot add `i32` to `str`
  --> main.vj:1:14
   |
 1 | let result = "hello" + 5;
   |              ^^^^^^^^^^^
   |              |
   |              `str` type here
   |
   = help: to concatenate, convert the number: `"hello" + 5.to_string()`
```

**Solution:** Convert types or use appropriate operations:
```vj
let result = "hello" + 5.to_string();  // "hello5"
// or
let result = "hello".len() + 5;  // 10
```

---

## Name Resolution Errors

### E0301: Undefined Variable

**What it means:** You used a variable that doesn't exist in the current scope.

**Example:**
```vj
fn main() {
    print(username);
}
```

**Error:**
```
error[E0301]: cannot find value `username` in this scope
  --> main.vj:2:11
   |
 2 |     print(username);
   |           ^^^^^^^^ not found in this scope
```

**Common causes:**
- Typo in variable name
- Variable defined in a different scope
- Variable defined after use
- Forgot to declare the variable

**Solution:**
```vj
fn main() {
    let username = "alice";
    print(username);
}
```

---

### E0302: Undefined Function

**What it means:** You called a function that doesn't exist.

**Example:**
```vj
fn main() {
    processs(data);  // typo!
}
```

**Error:**
```
error[E0302]: cannot find function `processs`
  --> main.vj:2:5
   |
 2 |     processs(data);
   |     ^^^^^^^^ not found
   |
   = help: did you mean `process`?
```

**Solution:** Fix the typo or import/define the function:
```vj
fn main() {
    process(data);
}
```

---

### E0305: Duplicate Definition

**What it means:** A name is defined more than once in the same scope.

**Example:**
```vj
fn main() {
    let x = 1;
    let x = 2;  // duplicate!
}
```

**Error:**
```
error[E0305]: duplicate definition of `x`
  --> main.vj:3:9
   |
 2 |     let x = 1;
   |         - first definition here
 3 |     let x = 2;
   |         ^ duplicate definition
```

**Solution:** Use a different name or use variable shadowing intentionally:
```vj
fn main() {
    let x = 1;
    let y = 2;
}

// Or intentional shadowing in a new scope:
fn main() {
    let x = 1;
    {
        let x = 2;  // shadows outer x
    }
}
```

---

## Lifetime Errors

### E0401: Cannot Borrow Mutably

**What it means:** You're trying to get mutable access while another reference exists.

**Example:**
```vj
let mut data = vec![1, 2, 3];
let first = &data[0];      // immutable borrow
data.push(4);              // mutable borrow - conflict!
print(first);              // immutable borrow used again
```

**Error:**
```
error[E0401]: cannot borrow `data` as mutable
  --> main.vj:3:1
   |
 2 | let first = &data[0];
   |              ---- immutable borrow occurs here
 3 | data.push(4);
   | ^^^^ cannot borrow as mutable
 4 | print(first);
   |       ----- immutable borrow later used here
```

**Solution:** Finish using the immutable reference before mutating:
```vj
let mut data = vec![1, 2, 3];
let first = data[0];  // Copy the value instead
data.push(4);
print(first);
```

Or restructure the code:
```vj
let mut data = vec![1, 2, 3];
print(&data[0]);  // Use immediately
data.push(4);     // Now safe to mutate
```

---

### E0402: Use After Move

**What it means:** You're using a value after it has been moved to a new owner.

**Example:**
```vj
let name = String::from("Alice");
let greeting = format("Hello, {}", name);  // name moved here
print(name);  // Error: name was moved!
```

**Error:**
```
error[E0402]: borrow of moved value: `name`
  --> main.vj:3:7
   |
 1 | let name = String::from("Alice");
   |     ---- move occurs because `name` has type `String`
 2 | let greeting = format("Hello, {}", name);
   |                                    ---- value moved here
 3 | print(name);
   |       ^^^^ value borrowed after move
```

**Solution:** Clone the value if you need to use it multiple times:
```vj
let name = String::from("Alice");
let greeting = format("Hello, {}", name.clone());
print(name);  // OK - we cloned it
```

Or use references:
```vj
let name = String::from("Alice");
let greeting = format("Hello, {}", &name);
print(name);  // OK - we only borrowed
```

---

### E0403: Dangling Reference

**What it means:** A reference would outlive the data it points to.

**Example:**
```vj
fn get_name() -> &str {
    let name = String::from("Alice");
    &name  // Returns reference to local variable!
}
```

**Error:**
```
error[E0403]: cannot return reference to local variable `name`
  --> main.vj:3:5
   |
 3 |     &name
   |     ^^^^^ returns a reference to data owned by the current function
```

**Solution:** Return the owned value instead:
```vj
fn get_name() -> String {
    String::from("Alice")
}
```

Or return a static string if the data is constant:
```vj
fn get_name() -> &'static str {
    "Alice"
}
```

---

## Semantic Errors

### E0502: Missing Return

**What it means:** A function that should return a value has a code path without a return.

**Example:**
```vj
fn divide(a: i32, b: i32) -> i32 {
    if b != 0 {
        return a / b;
    }
    // What if b == 0? No return!
}
```

**Error:**
```
error[E0502]: missing return value
  --> main.vj:1:1
   |
 1 | fn divide(a: i32, b: i32) -> i32 {
   | ^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^ not all paths return a value
```

**Solution:** Ensure all paths return a value:
```vj
fn divide(a: i32, b: i32) -> Option<i32> {
    if b != 0 {
        return Some(a / b);
    }
    return None;
}
```

---

### E0506: Immutable Variable

**What it means:** You're trying to modify a variable that isn't mutable.

**Example:**
```vj
let count = 0;
count = 1;  // Error: count is not mutable!
```

**Error:**
```
error[E0506]: cannot assign to immutable variable `count`
  --> main.vj:2:1
   |
 1 | let count = 0;
   |     ----- variable declared here (not mutable)
 2 | count = 1;
   | ^^^^^^^^^ cannot assign
   |
   = help: make the variable mutable: `let mut count = 0;`
```

**Solution:** Declare the variable as mutable:
```vj
let mut count = 0;
count = 1;  // OK
```

---

## Module Errors

### E0601: Circular Import

**What it means:** Two or more modules import each other, creating a cycle.

**Example:**
```vj
// a.vj
import b;

// b.vj
import a;  // Circular!
```

**Error:**
```
error[E0601]: circular import detected
  --> b.vj:1:1
   |
 1 | import a;
   | ^^^^^^^^^ creates import cycle: a -> b -> a
```

**Solution:** Restructure code to break the cycle:
```vj
// common.vj - shared types/functions
pub struct Data { ... }

// a.vj
import common;

// b.vj
import common;
```

---

## Common Warnings

### W0101: Unused Variable

**What it means:** You declared a variable but never used it.

```vj
let x = calculate();  // x is never used
```

**Solution:** Either use the variable or prefix with underscore:
```vj
let _x = calculate();  // Intentionally unused
```

### W0102: Unused Import

**What it means:** You imported a module but never used it.

```vj
import std.io;  // Never used
```

**Solution:** Remove the unused import or use it:
```vj
// Just remove the line if not needed
```

### W0103: Dead Code

**What it means:** Code can never be executed.

```vj
fn example() -> i32 {
    return 42;
    print("unreachable");  // This never runs
}
```

**Solution:** Remove the dead code or fix the logic.

---

## Getting Help

### Using vj explain

Get detailed information about any error:

```bash
vj explain E0308
```

### Search for Help

```bash
vj explain --search "borrow"
```

### Common Resources

- **Language Reference**: https://vj-lang.org/docs
- **Standard Library**: https://vj-lang.org/std
- **Community Forum**: https://discuss.vj-lang.org
- **Issue Tracker**: https://github.com/vjlanguage/vj/issues

### Reporting Bugs

If you encounter an Internal Compiler Error (ICE) or believe you've found a bug, please report it:

1. **Collect information:**
   - Error message
   - Minimal code example
   - VJ version (`vj --version`)
   - OS and architecture

2. **Open an issue:** https://github.com/vjlanguage/vj/issues/new

---

*For the complete error code reference, see [ERROR_CODES.md](error-codes.md)*
*Last updated: January 2026*
