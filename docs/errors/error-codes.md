# Error Code Reference

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document provides a comprehensive catalog of all error and warning codes in the VJ Language compiler.

## Table of Contents

- [Error Code Format](#error-code-format)
- [Syntax Errors (E01xx)](#syntax-errors-e01xx)
- [Type Errors (E02xx)](#type-errors-e02xx)
- [Name Resolution Errors (E03xx)](#name-resolution-errors-e03xx)
- [Lifetime Errors (E04xx)](#lifetime-errors-e04xx)
- [Semantic Errors (E05xx)](#semantic-errors-e05xx)
- [Module Errors (E06xx)](#module-errors-e06xx)
- [Pattern Errors (E07xx)](#pattern-errors-e07xx)
- [Concurrency Errors (E08xx)](#concurrency-errors-e08xx)
- [Warnings (W0xxx)](#warnings-w0xxx)
- [Internal Errors (I0xxx)](#internal-errors-i0xxx)

---

## Error Code Format

```
[Level][Category][Number]

Level:
  E = Error (must fix)
  W = Warning (should fix)
  I = Internal (compiler bug)

Category:
  01xx = Syntax
  02xx = Types
  03xx = Names
  04xx = Lifetimes
  05xx = Semantics
  06xx = Modules
  07xx = Patterns
  08xx = Concurrency

Example: E0308 = Error, Type category, #8
```

---

## Syntax Errors (E01xx)

### E0101: Expected Token

A specific token was expected but not found.

```vj
// Error
let x = 42
//        ^ expected `;`

// Fix
let x = 42;
```

### E0102: Unexpected Token

An unexpected token was encountered.

```vj
// Error
let let x = 42;
//  ^^^ unexpected token `let`

// Fix
let x = 42;
```

### E0103: Unclosed Delimiter

A closing delimiter is missing.

```vj
// Error
fn main() {
    if true {
        print("hello");
    // missing }
}

// Fix
fn main() {
    if true {
        print("hello");
    }
}
```

### E0104: Mismatched Delimiter

Closing delimiter doesn't match opening.

```vj
// Error
let arr = [1, 2, 3);
//                ^ expected `]`, found `)`

// Fix
let arr = [1, 2, 3];
```

### E0105: Invalid Character

An invalid character was found in source.

```vj
// Error
let price = 100€;
//             ^ invalid character `€`

// Fix
let price = 100;
let currency = "EUR";
```

### E0106: Unterminated String

String literal not closed.

```vj
// Error
let msg = "hello
//        ^ unterminated string literal

// Fix
let msg = "hello";
```

### E0107: Invalid Number Literal

Number literal has invalid format.

```vj
// Error
let x = 0b102;
//         ^ invalid digit `2` in binary literal

// Fix
let x = 0b101;
```

### E0108: Invalid Escape Sequence

Unknown escape sequence in string.

```vj
// Error
let s = "hello\z";
//            ^^ unknown escape sequence `\z`

// Fix
let s = "hello\\z";  // or "helloz"
```

---

## Type Errors (E02xx)

### E0201: Type Mismatch

Types are incompatible.

```vj
// Error
fn add(a: i32, b: i32) -> i32 {
    return "result";
//         ^^^^^^^^ expected `i32`, found `str`
}

// Fix
fn add(a: i32, b: i32) -> i32 {
    return a + b;
}
```

### E0202: Cannot Infer Type

Type cannot be automatically determined.

```vj
// Error
let x = [];
//      ^^ cannot infer type for empty collection

// Fix
let x: Vec<i32> = [];
```

### E0203: Invalid Cast

Cannot convert between types.

```vj
// Error
let s = "hello" as i32;
//      ^^^^^^^^^^^^^^ cannot cast `str` to `i32`

// Fix
let s = "42".parse::<i32>()?;
```

### E0204: Binary Operator Type Error

Operator not defined for operand types.

```vj
// Error
let x = "hello" - 5;
//      ^^^^^^^^^^^ cannot subtract `i32` from `str`

// Fix
let x = "hello".len() - 5;
```

### E0205: Unary Operator Type Error

Operator not applicable to type.

```vj
// Error
let x = -"hello";
//      ^^^^^^^^ cannot negate type `str`

// Fix
let x = -42;
```

### E0206: Expected Function Type

Expression is not callable.

```vj
// Error
let x = 42;
x();
// ^ `i32` is not callable

// Fix
let x = || 42;
x();
```

### E0207: Expected Indexable Type

Type does not support indexing.

```vj
// Error
let x = 42;
x[0];
// ^ cannot index into type `i32`

// Fix
let x = [42];
x[0];
```

### E0208: Expected Iterable Type

Type cannot be iterated.

```vj
// Error
for item in 42 {
//          ^^ `i32` is not iterable
}

// Fix
for item in [42] {
}
```

### E0209: Recursive Type Without Indirection

Type infinitely recurses.

```vj
// Error
struct Node {
    next: Node  // infinite size!
}

// Fix
struct Node {
    next: Box<Node>  // use pointer
}
```

### E0210: Conflicting Trait Implementations

Multiple implementations conflict.

```vj
// Error
impl Display for i32 { ... }  // conflicts with std impl

// Fix
// Use newtype pattern
struct MyInt(i32);
impl Display for MyInt { ... }
```

---

## Name Resolution Errors (E03xx)

### E0301: Undefined Variable

Variable not found in scope.

```vj
// Error
print(username);
//    ^^^^^^^^ cannot find value `username` in this scope

// Fix
let username = "alice";
print(username);
```

### E0302: Undefined Function

Function not found.

```vj
// Error
processs(data);
// ^^^^^^^^ cannot find function `processs`
// help: did you mean `process`?

// Fix
process(data);
```

### E0303: Undefined Type

Type not found.

```vj
// Error
let x: HashMap<str, i32>;
//     ^^^^^^^ not found in this scope
// help: add `import std.collections.HashMap;`

// Fix
import std.collections.HashMap;
let x: HashMap<str, i32>;
```

### E0304: Undefined Module

Module not found.

```vj
// Error
import utils.helpers;
//     ^^^^^ module not found

// Fix
// Create utils/helpers.vj or check path
```

### E0305: Duplicate Definition

Name defined multiple times.

```vj
// Error
let x = 1;
let x = 2;
//  ^ duplicate definition of `x`

// Fix
let x = 1;
let y = 2;  // or shadow intentionally with block
```

### E0306: Private Access

Accessing private item.

```vj
// Error
mod utils {
    fn helper() { }  // private by default
}
utils::helper();
//     ^^^^^^ function `helper` is private

// Fix
mod utils {
    pub fn helper() { }  // make public
}
```

### E0307: Ambiguous Name

Name resolves to multiple items.

```vj
// Error
import a.foo;
import b.foo;  // both define `foo`
foo();
// ^ ambiguous: could be `a::foo` or `b::foo`

// Fix
a::foo();  // or b::foo()
```

---

## Lifetime Errors (E04xx)

### E0401: Cannot Borrow Mutably

Value already borrowed.

```vj
// Error
let mut data = vec![1, 2, 3];
let r1 = &data;
let r2 = &mut data;  // cannot borrow mutably
//       ^^^^^^^^^^ mutable borrow occurs here
print(r1);
// -- immutable borrow later used here

// Fix
let r1 = &data;
print(r1);
// r1 no longer used
let r2 = &mut data;  // OK now
```

### E0402: Use After Move

Value used after being moved.

```vj
// Error
let s = String::from("hello");
let t = s;  // s moved to t
print(s);
//    ^ value borrowed after move

// Fix
let s = String::from("hello");
let t = s.clone();
print(s);
```

### E0403: Dangling Reference

Reference outlives referent.

```vj
// Error
fn get_ref() -> &str {
    let s = String::from("hello");
    &s
//  ^^ returns a reference to data owned by the function
}

// Fix
fn get_string() -> String {
    String::from("hello")
}
```

### E0404: Cannot Move Out of Borrowed

Moving from borrowed content.

```vj
// Error
fn take(v: Vec<i32>) { }
fn process(v: &Vec<i32>) {
    take(*v);
//       ^^ cannot move out of borrowed content
}

// Fix
fn process(v: &Vec<i32>) {
    take(v.clone());
}
```

### E0405: Lifetime Mismatch

Lifetimes don't match requirements.

```vj
// Error
fn longest(a: &str, b: &str) -> &str {
//         ---- has lifetime '1
//                   ---- has lifetime '2
    if a.len() > b.len() { a } else { b }
//  ^ returning value with inconsistent lifetimes

// Fix
fn longest<'a>(a: &'a str, b: &'a str) -> &'a str {
    if a.len() > b.len() { a } else { b }
}
```

---

## Semantic Errors (E05xx)

### E0501: Unreachable Code

Code can never be executed.

```vj
// Error
fn example() -> i32 {
    return 42;
    print("never reached");
//  ^^^^^^^^^^^^^^^^^^^^^^ unreachable code
}

// Fix
fn example() -> i32 {
    print("before return");
    return 42;
}
```

### E0502: Missing Return

Function missing return value.

```vj
// Error
fn add(a: i32, b: i32) -> i32 {
    a + b;  // missing return
//  ^^^^^ missing return value
}

// Fix
fn add(a: i32, b: i32) -> i32 {
    return a + b;
}
```

### E0503: Break Outside Loop

Break statement outside loop.

```vj
// Error
fn example() {
    break;
//  ^^^^^ `break` outside of a loop

// Fix
fn example() {
    while true {
        break;
    }
}
```

### E0504: Continue Outside Loop

Continue statement outside loop.

```vj
// Error
fn example() {
    continue;
//  ^^^^^^^^ `continue` outside of a loop
}

// Fix
fn example() {
    for i in 0..10 {
        if i < 5 { continue; }
    }
}
```

### E0505: Invalid Assignment Target

Cannot assign to expression.

```vj
// Error
1 + 2 = 3;
//^^^^ invalid assignment target

// Fix
let x = 1 + 2;
```

### E0506: Immutable Variable

Assigning to immutable variable.

```vj
// Error
let x = 1;
x = 2;
// ^ cannot assign to immutable variable `x`

// Fix
let mut x = 1;
x = 2;
```

### E0507: Division by Zero

Compile-time division by zero.

```vj
// Error
let x = 42 / 0;
//      ^^^^^^ division by zero

// Fix
let divisor = get_divisor();
if divisor != 0 {
    let x = 42 / divisor;
}
```

### E0508: Integer Overflow

Compile-time integer overflow.

```vj
// Error
let x: i8 = 200;
//          ^^^ value 200 overflows `i8` (max 127)

// Fix
let x: i16 = 200;
```

---

## Module Errors (E06xx)

### E0601: Circular Import

Modules import each other.

```vj
// Error
// a.vj imports b.vj
// b.vj imports a.vj
// ^ circular import detected

// Fix
// Refactor to break the cycle
// Move shared code to a third module
```

### E0602: Module Not Found

Cannot find module file.

```vj
// Error
import utils.missing;
//           ^^^^^^^ file not found: utils/missing.vj

// Fix
// Create the file or fix the path
```

### E0603: Invalid Module Path

Module path is invalid.

```vj
// Error
import ..utils;
//     ^^ invalid module path

// Fix
import utils;
```

---

## Pattern Errors (E07xx)

### E0701: Non-Exhaustive Patterns

Match doesn't cover all cases.

```vj
// Error
match option {
    Some(x) => print(x),
//  ^^^^^^^ pattern `None` not covered
}

// Fix
match option {
    Some(x) => print(x),
    None => print("nothing"),
}
```

### E0702: Unreachable Pattern

Pattern never matches.

```vj
// Error
match x {
    _ => "any",
    0 => "zero",  // unreachable
//  ^ unreachable pattern
}

// Fix
match x {
    0 => "zero",
    _ => "any",
}
```

### E0703: Invalid Pattern

Pattern syntax is invalid.

```vj
// Error
let (a, ) = (1, 2);
//  ^^^^^ expected 2 elements, found 1

// Fix
let (a, b) = (1, 2);
```

---

## Concurrency Errors (E08xx)

### E0801: Data Race Possible

Potential data race detected.

```vj
// Error
let mut data = vec![1, 2, 3];
spawn(|| {
    data.push(4);  // data race!
//  ^^^^ may race with main thread
});
data.push(5);

// Fix
let data = Arc::new(Mutex::new(vec![1, 2, 3]));
```

### E0802: Send Not Satisfied

Type cannot be sent between threads.

```vj
// Error
let rc = Rc::new(42);
spawn(move || {
    print(rc);
//       ^^ `Rc<i32>` cannot be sent between threads safely
});

// Fix
let arc = Arc::new(42);
spawn(move || {
    print(arc);
});
```

### E0803: Sync Not Satisfied

Type not safe for shared access.

```vj
// Error
let cell = RefCell::new(42);
// Use from multiple threads...
// ^ `RefCell<i32>` cannot be shared between threads safely

// Fix
let mutex = Mutex::new(42);
```

---

## Warnings (W0xxx)

### W0101: Unused Variable

Variable is never used.

```vj
// Warning
let x = 42;  // unused
//  ^ warning: unused variable `x`

// Fix
let _x = 42;  // prefix with underscore
// or use the variable
```

### W0102: Unused Import

Import is not used.

```vj
// Warning
import std.io;  // unused
// ^ warning: unused import

// Fix
// Remove the import or use it
```

### W0103: Unused Function

Function is never called.

```vj
// Warning
fn helper() { }  // never called
// ^ warning: function `helper` is never used

// Fix
// Remove or call the function
```

### W0104: Dead Code

Code has no effect.

```vj
// Warning
fn example() {
    1 + 2;  // result not used
//  ^^^^^ warning: expression result unused
}

// Fix
let _ = 1 + 2;  // explicitly ignore
```

### W0201: Deprecated Feature

Using deprecated API.

```vj
// Warning
old_function();  
// ^ warning: `old_function` is deprecated: use `new_function` instead

// Fix
new_function();
```

### W0301: Implicit Type Conversion

Implicit conversion may lose data.

```vj
// Warning
let x: i32 = 42;
let y: i8 = x;  // may truncate
// ^ warning: implicit conversion may truncate

// Fix
let y: i8 = x as i8;  // explicit
```

---

## Internal Errors (I0xxx)

These indicate compiler bugs. Please report them!

### I0001: Internal Compiler Error

Unexpected condition in compiler.

```
internal error[I0001]: unexpected state in type checker
  --> compiler/src/types.cpp:1234
  
This is a bug. Please report it at:
https://github.com/vjlanguage/vj/issues
```

### I0002: Assertion Failed

Internal assertion failed.

```
internal error[I0002]: assertion failed: node != NULL
  --> compiler/src/ast.cpp:567
  
This is a bug. Please report it.
```

---

## Using This Reference

### Looking Up Error Codes

```bash
# Get explanation for error
vj explain E0308

# Search for errors containing keyword
vj explain --search "type"
```

### Suppressing Warnings

```vj
// Suppress specific warning
#[allow(W0101)]
let unused = 42;

// Suppress all warnings in block
#[allow(warnings)]
fn old_code() {
    // ...
}
```

### Treating Warnings as Errors

```bash
# Command line
vj build --deny-warnings

# Or in config
# .vj/config.toml
[build]
deny_warnings = true
```

---

*Last updated: January 2026*
