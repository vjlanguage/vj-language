# VJ Language Reference

<!-- VJ-DOC-SCOPE: partial; reviewed 2026-12-06 -->
> **Applicability:** Source-linked syntax reference. The grammar, feature
> contracts, and executable tests remain the authorities for individual syntax
> and runtime claims; this document is not a selected-product acceptance list.

> This is user-facing reference documentation. The executable syntax source of
> truth is the grammar builder and default LL(*) parser identified in
> `docs/design/grammar.md`; examples here are checked independently and are not
> a second grammar implementation.
>
> Blocks marked `pseudocode` illustrate syntax or a backend-specific surface;
> they are not standalone acceptance evidence for the selected product.

## Table of Contents

1. [Introduction](#introduction)
2. [Lexical Structure](#lexical-structure)
3. [Types](#types)
4. [Variables and Constants](#variables-and-constants)
5. [Operators](#operators)
6. [Control Flow](#control-flow)
7. [Functions](#functions)
8. [Structs](#structs)
9. [Pattern Matching](#pattern-matching)
10. [Generic Functions](#generic-functions)
11. [Error Handling](#error-handling)
12. [Modules and Imports](#modules-and-imports)
13. [Concurrency](#concurrency)
14. [Macros and Metaprogramming](#macros-and-metaprogramming)

---

## Introduction

VJ (pronounced "vee-jay") is a high-performance systems programming language designed for:
- Game development
- Web development  
- Performance-critical applications

VJ combines the simplicity of modern scripting languages with the performance of systems languages like C and Rust.

### Hello World

```vj,pseudocode
func main() {
    println("Hello, VJ!")
}
```

---

## Lexical Structure

### Comments

```vj,pseudocode
// Single-line comment

/*
   Multi-line comment
   can span multiple lines
*/

/// Documentation comment (for API docs)
/// @param name Description of parameter
func example(name: string) {
    println(name)
}

func main() {
    example("VJ")
}
```

### Identifiers

Identifiers start with a letter or underscore, followed by letters, digits, or underscores:

```vj,pseudocode
func main() {
    let variableName = 10
    let camelCase = 20
    let 变量 = "UTF-8 identifiers are accepted by the lexer"
    println(variableName + camelCase)
    println(变量)
}
```

### Keywords

```text
activity    as          async       await       break       catch
comptime    const       continue    defer       delete      elif
else        effect      enum        export      false       finally
fn          for         from        func        get         if
impl        import      in          instanceof
interface   let         macro       match       mod         mut
new         null        operator    pub         readonly    return
set         static      struct      super       this        throw
true        try         type        typeof      undefined   use
while
```

`use` is reserved but has no declaration semantics; use `import` for local
bindings and `export ... from` for re-exports.

### Keyword capability status

| Status | Keywords | Current language contract |
|--------|-----------|---------------------------|
| Implemented | `macro`, `operator` | Active syntax with parser and downstream regression ownership. |
| Async syntax | `async`, `await` | Node-aligned async functions and sequential await; see the async/await contract below. |
| Workflow syntax | `activity`, `effect` | Workflow declarations and effect clauses; see the workflow grammar specification. |
| Reserved/rejected | `use` | `use ...` and `pub use ...` are rejected; use canonical imports and re-exports. |
| Other reserved keywords | All remaining listed keywords | Lexed as keywords; support depends on the documented grammar and backend surface. |

### Literals

#### Integer Literals

```vj,pseudocode
func main() {
    let decimal = 42
    let hex = 0xFF          // Hexadecimal
    let binary = 0b1010     // Binary
    let octal = 0o755       // Octal
    let withSep = 1_000_000 // Underscores for readability
    println(decimal + hex + binary + octal + withSep)
}
```

#### Floating-Point Literals

```vj,pseudocode
func main() {
    let pi = 3.14159
    let scientific = 2.5e10
    let negativeExp = 1.5e-3
    println(pi + scientific + negativeExp)
}
```

#### String Literals

```vj,pseudocode
func main() {
    let simple = "Hello, World!"
    let single = 'Also valid'
    let multiline = """
        Multi-line string
        preserves formatting
    """

    // String interpolation (double quotes and backticks)
    let name = "Alice"
    let greeting = "Hello, ${name}!"
    let computed = "Sum: ${2 + 2}"
    let backtick = `Hello, ${name}!`
    println(simple)
    println(single)
    println(multiline)
    println(greeting)
    println(computed)
    println(backtick)
}
```

#### Boolean and Null Literals

```vj,pseudocode
func main() {
    let yes = true
    let no = false
    let nothing = null
    let missing = undefined
    println(yes)
    println(no)
    println(nothing)
    println(missing)
}
```

---

## Types

### Primitive Types

| Type | Description | Example |
|------|-------------|---------|
| `int` | 64-bit signed integer | `42` |
| `float` | 64-bit floating point | `3.14` |
| `bool` | Boolean value | `true`, `false` |
| `string` | UTF-8 string | `"hello"` |
| `void` | No value | Used for functions |
| `null` | Null value | `null` |

`int` and `float` are the only public numeric types. `int` uses a signed 64-bit
representation with two's-complement wrapping arithmetic; integer division truncates
toward zero and the remainder keeps the dividend's sign. `float` uses IEEE-754 binary64.
Mixed `int`/`float` arithmetic and comparisons promote the integer operand to `float`.
Names such as `i32`, `u64`, `f32`, and `f64` are backend IR terms, not VJ source types.

### Type Annotations

```vj,pseudocode
func main() {
    let x: int = 42
    let name: string = "Alice"
    let ratio: float = 0.5
    let flag: bool = true
    println(x)
    println(name)
    println(ratio)
    println(flag)
}
```

### Arrays

```vj,pseudocode
func main() {
    let numbers: [int] = [1, 2, 3, 4, 5]
    let names: [string] = ["Alice", "Bob", "Charlie"]

    // Access elements
    let first = numbers[0]
    let last = numbers[len(numbers) - 1]

    // Nested arrays
    let matrix: [[int]] = [[1, 2], [3, 4]]

    // Fixed-size arrays preserve their declared length in the type system.
    let triple: [int; 3] = [1, 2, 3]
    println(first)
    println(last)
    println(len(names) + len(matrix) + len(triple))
}
```

`[T]` is the canonical dynamic array type and `[T; N]` is a fixed-size array.
Legacy postfix and prefix array type spellings are not VJ syntax.

Arrays do not currently expose JavaScript-style instance methods. Use indexing and
`len(array)` for core operations, or import `std.array` for `push`, `pop`, `getAt`,
`at`, `set`, `contains`, `reverse`, and `sort`. Passing an array literal through
`any` preserves its native array storage: `std.json.arrayGetValue` returns the
stored element, so reference values retain aliasing, while `std.json.clone`
creates a deep isolated copy. `arrayPushValue`, `arraySetValue`, and
`arrayLength` work for both literal-backed VJ arrays and JSON array handles.
Array literal spread (`[...values]`) copies elements from an array source
left-to-right; non-array spread operands are rejected during type checking.
Object literals support `{ ...obj, key: value }` merge with later keys winning.
Array equality compares lengths and elements recursively, including nested
arrays, in VM and native execution.

### Tuple, Object, and Struct Literals

```vj,pseudocode
struct Point {
    x: int
    y: int
}

func main() {
    let grouped = (1 + 2)
    let singleton = (1,)
    let pair = (1, 2)
    let payload = { name: "vj", retries: 3 }
    let point = Point { x: 1, y: 2 }
    println(grouped)
    println(singleton)
    println(pair)
    println(payload.name)
    println(point.x)
}
```

`(expr)` groups an expression. `()` creates a zero-element tuple. A trailing
comma turns a non-empty form into a tuple literal, so `(1,)` and `(1, 2)` create tuples. `{ key: value }` creates an
anonymous object literal expression with identifier or string keys. Object keys
retain source insertion order; duplicate keys are semantic errors. Missing
dynamic members evaluate to `null`, and `undefined` is an alias for `null` in
object values and JSON serialization. `std.json.objectGet` returns a detached
owned value, while `std.json.clone` returns a deep isolated copy; mutations to
either do not update the original unless the replacement is written with
`objectSet`. `TypeName {
... }` and `Type::Variant { ... }` create typed struct or enum-variant values;
they are not anonymous object literals. Anonymous `{ ... }` literals have the
standalone open type `object` (assignable to `any`). Bare `any` is not
implicitly assignable to concrete types and does not allow `.` / `?.` / field
writes; narrow with `value as T` or `json.asObject` / `std.object.asObject`.
There is still no separate
JSON literal syntax; parse/stringify/wire conversion is explicit through
`std.json`, and open-object CRUD prefers `std.object`. Product JSON wire
values use `std.jsonValue.JsonValue` / `JsonValueOrNull` (`JsonValue?`):
implicit assignment into concrete scalars is forbidden; narrow with
`value as T` or typed `std.json` helpers, and ingress from bare `any` with
`jsonValue.fromAny`. Process configuration is composed from `std.env`,
`std.fs` file reads, and `std.json` decode — there is no public
`std.config` module.

Grouping and tuple forms are intentionally distinct:

```vj,pseudocode
func main() {
    let value = 1
    let left = 2
    let right = 3
    let emptyTuple = ()
    let grouped = (value)
    let singletonTuple = (value,)
    let pairTuple = (left, right)
    let values = [left, right]
    println(emptyTuple)
    println(grouped)
    println(singletonTuple)
    println(pairTuple)
    println(values[0])
}
```

The form `(,)` is invalid and must be rejected by the parser. Square brackets
always introduce an array literal, including an empty array `[]` or nested
arrays such as `[[1], [2]]`.

Generic functions preserve this distinction: passing `{ key: value }` to a
generic value parameter keeps an anonymous object value, including nested
objects and arrays. Wrapping that value in `any` or sending it through
`std.json` does not make it a typed struct; typed construction still requires
`TypeName { ... }`.

### Generic, Pointer, and Reference Types

```vj,pseudocode
type Names = [string];
type IntPointer = *int;
type IntReference = &int;
type FixedReference = &[int; 4];

func main() {
    let names: Names = ["VJ"]
    println(len(names))
}
```

`*T` and `&T` bind to the complete type expression on their right. Therefore
`*int?` means a pointer to nullable `int`. A nullable pointer is written
`(*int)?`; the same parenthesized rule applies to nullable references and
nullable function types.

### Nullable Types

```vj,pseudocode
func main() {
    let maybe: int? = null      // Can be int or null
    let value: int? = 42

    // Safe access
    if maybe != null {
        println(maybe)
    }
    if value != null {
        println(value)
    }
}
```

### Union Types

```vj,pseudocode
func main() {
    mut result: int | string = "error"
    result = 42  // Also valid
    println(result)
}
```

Runtime type-introspection spellings such as `typeof` and `instanceof` remain
reserved and are currently rejected rather than exposed as executable operators.

### Metaprogramming contract

VJ keeps three metaprogramming layers separate. Preprocessor directives are
source/token transforms that run before language parsing. A language `macro`
declaration has exactly one expression in its body and is invoked with
`@name(...)`; declaration and call source locations are preserved in the AST.
`comptime` accepts the implemented expression/statement forms and materializes
their values through the compile-time evaluator before IR generation. All three
forms use the LL(*) parser's direct owners; they do not fall back to recursive
descent. Unsupported compile-time inputs are rejected before code generation.

### Function Types

```vj,pseudocode
func main() {
    let add: fn(int, int) -> int = (a: int, b: int) => a + b
    let greet: func(string) -> void = (name: string) => {
        println("Hello, ${name}")
    }
    println(add(2, 3))
    greet("VJ")
}
```

`func(P1, P2) -> T` and `fn(P1, P2) -> T` are equivalent function-type spellings.
Named variadic slots use postfix ellipsis, for example
`func(first: string, rest: any...) -> void`; an unnamed `func(any...)` slot is
invalid.
The formatter emits `func`. Parentheses without `func` or `fn` group a type;
they do not define a function type.

### Interfaces

An interface declares required methods. A type states that it implements an
interface with `impl Interface for Type`; the compiler checks that the
implementation supplies every required method with matching parameter and
return types.

```vj
interface Renderable {
    func render() -> string;
}

struct Label {
    text: string,
}

impl Renderable for Label {
    func render(self: Label) -> string {
        return self.text;
    }
}
```

Interface data fields are rejected. Use a method when callers need behavior
that different types can provide through different internal layouts.

A generic constraint such as `T: Renderable` checks conformance at compile
time and keeps the concrete type `T` in the generic function. A parameter or
return type written as `Renderable` is an interface value: it can hold
different implementing types, and method calls dispatch through the stored
implementation at runtime.

```vj
func renderGeneric<T: Renderable>(value: T) -> string {
    return value.render();
}

func renderDynamic(value: Renderable) -> string {
    return value.render();
}
```

---

## Variables and Constants

### Variable Declaration

```vj,pseudocode
func main() {
    // Immutable (default)
    let x = 42
    let name = "Alice"

    // Mutable
    mut counter = 0
    counter += 1

    // With type annotation
    let value: float = 3.14
    mut items: [string] = []
    println(x)
    println(name)
    println(counter)
    println(value)
    println(len(items))
}
```

### Constants

```vj,pseudocode
func main() {
    const PI = 3.14159
    const MAX_SIZE = 1024
    const APP_NAME = "MyApp"
    println(PI)
    println(MAX_SIZE)
    println(APP_NAME)
}
```

### Destructuring

```vj,pseudocode
struct Point {
    x: int
    y: int
}

func main() {
    // Array destructuring
    let [a, b, c] = [1, 2, 3]
    let [first, ...rest] = [1, 2, 3, 4, 5]

    // Struct destructuring
    let point = Point { x: 10, y: 20 }
    let { x, y } = point
    let user = { name: "VJ", age: 1 }
    let { name: userName, age } = user
    let Point { x: pointX, .. } = point
    println(a + b + c + first + len(rest) + x + y + age + pointX)
    println(userName)
}
```

`..` ignores unmentioned struct fields and never introduces a binding. Named
struct patterns require the subject to have the same struct type. Outside
`match`, declaration and `for in` patterns must be irrefutable; assignments may
only target existing mutable bindings, wildcards, and nested array, tuple, or
struct forms. Literal, variant, range, OR, and guard patterns remain exclusive
to `match` because those contexts define no failure branch.

---

## Operators

### Arithmetic Operators

| Operator | Description | Example |
|----------|-------------|---------|
| `+` | Addition | `a + b` |
| `-` | Subtraction | `a - b` |
| `*` | Multiplication | `a * b` |
| `/` | Division | `a / b` |
| `%` | Modulo | `a % b` |
| `**` | Power | `a ** b` |

### Comparison Operators

| Operator | Description | Example |
|----------|-------------|---------|
| `==` | Equal | `a == b` |
| `!=` | Not equal | `a != b` |
| `<` | Less than | `a < b` |
| `>` | Greater than | `a > b` |
| `<=` | Less or equal | `a <= b` |
| `>=` | Greater or equal | `a >= b` |

### Logical Operators

| Operator | Description | Example |
|----------|-------------|---------|
| `&&` | Logical AND | `a && b` |
| `\|\|` | Logical OR | `a \|\| b` |
| `!` | Logical NOT | `!a` |

### Bitwise Operators

| Operator | Description | Example |
|----------|-------------|---------|
| `&` | Bitwise AND | `a & b` |
| `\|` | Bitwise OR | `a \| b` |
| `^` | Bitwise XOR | `a ^ b` |
| `~` | Bitwise NOT | `~a` |
| `<<` | Left shift | `a << 2` |
| `>>` | Right shift | `a >> 2` |

### Assignment Operators

```vj,pseudocode
func main() {
    mut x = 10      // Assignment
    x += 5          // Add and assign
    x -= 3          // Subtract and assign
    x *= 2          // Multiply and assign
    x /= 4          // Divide and assign
    x %= 3          // Modulo and assign
    x++             // Increment
    x--             // Decrement
    println(x)
}
```

### Other Operators

```vj,pseudocode
// Ternary
let max = a > b ? a : b

// Member access
let name = person.name

// Index access
let item = array[0]

// Function call
let result = calculate(x, y)
```

The ternary operator is retained as a future-facing syntax sketch; it is not
an executable expression in the current type-checking contract.

`typeof`, `instanceof`, `new`, and `delete` are reserved keywords in the current
language contract. Source files may use them only as future-facing reserved
spellings; the parser rejects executable expressions that rely on them.

---

## Control Flow

### If Statement

```vj,pseudocode
func main() {
    let x = 1
    mut grade = "F"
    if x > 0 {
        println("Positive")
    } else if x < 0 {
        println("Negative")
    } else {
        println("Zero")
    }

    let score = 95
    if score >= 90 {
        grade = "A"
    } elif score >= 80 {
        grade = "B"
    } elif score >= 70 {
        grade = "C"
    }
    println(grade)
}
```

### While Loop

```vj,pseudocode
func main() {
    mut i = 0
    while i < 3 {
        println(i)
        i++
    }
}
```

### For Loop

```vj,pseudocode
func main() {
    // C-style for loop
    for (mut i = 0; i < 3; i++) {
        println(i)
    }

    // Range-based for-in
    let items = ["a", "b"]
    for item in items {
        println(item)
    }

    // Typed Map/Set handles: iterate snapshots from std.collections (no
    // direct `for x in mapHandle` syntax).
    // for entry in collections.typedMapEntries(mapId) {
    //     let pair = entry as [any]
    //     // pair[0] key, pair[1] value
    // }
    // for value in collections.typedSetValues(setId) { ... }

    // With index
    for (mut index = 0; index < len(items); index++) {
        println("${index}: ${items[index]}")
    }
}
```

### Break and Continue

```vj,pseudocode
func main() {
    for (mut i = 0; i < 10; i++) {
        if i == 5 {
            break       // Exit loop
        }
        if i % 2 == 0 {
            continue    // Skip to next iteration
        }
        println(i)
    }
}
```

---

## Functions

### Function Declaration

```vj,pseudocode
func add(a: int, b: int) -> int {
    return a + b
}

func greet(name: string) {
    println("Hello, ${name}!")
}

// Return type inference
func multiply(a: int, b: int) -> int {
    return a * b  // Returns int
}

func main() {
    println(add(2, 3))
    greet("VJ")
    println(multiply(4, 5))
}
```

### Default Parameters

```vj,pseudocode
func greet(name: string, greeting: string = "Hello") {
    println("${greeting}, ${name}!")
}

func main() {
    greet("Alice")              // Hello, Alice!
    greet("Bob", "Hi")          // Hi, Bob!
}
```

### Variadic Functions

```vj,pseudocode
func printAll(numbers: any...) -> void {
    println(numbers)
}

func main() {
    printAll(1, 2, 3, 4, 5)
}
```

### Lambda Expressions

```vj,pseudocode
func apply(value: int, callback: func(int) -> int) -> int {
    return callback(value)
}

func main() {
    // Arrow function
    let add = (a: int, b: int) => a + b

    // With block body
    let calculate = (x: int) => {
        let temp = x * 2
        return temp + 1
    }

    // As a callback to a typed function
    let doubled = apply(4, (x: int) => x * 2)
    println(add(2, 3))
    println(calculate(4))
    println(doubled)
}
```

### Closures

```vj,pseudocode
func counter() -> func() -> int {
    mut count = 0
    return () => {
        count++
        return count
    }
}

func main() {
    let c = counter()
    println(c())  // 1
    println(c())  // 2
    println(c())  // 3
}
```

### Generic Functions

```vj,pseudocode
func identity<T>(value: T) -> T {
    return value
}

func main() {
    let x = identity<int>(42)
    let y = identity("hello")  // Type inferred
    println(x)
    println(y)
}
```

Tuple-returning generic functions are not part of the current executable
contract; they remain a future generic-composition boundary rather than an
active example.

---

## Structs

### Struct Declaration

```vj,pseudocode
struct Point {
    x: float
    y: float
}

struct Rectangle {
    x: float
    y: float
    width: float
    height: float
}
```

### Creating Instances

```vj,pseudocode
let origin = Point { x: 0, y: 0 }
let rect = Rectangle { x: 10, y: 20, width: 100, height: 50 }
```

### Methods

```vj,pseudocode
struct Point {
    x: float
    y: float

    func distance(self: Point, other: Point) -> float {
        let dx = other.x - self.x
        let dy = other.y - self.y
        return sqrt(dx * dx + dy * dy)
    }

    func translate(self: Point, dx: float, dy: float) -> Point {
        return Point { x: self.x + dx, y: self.y + dy }
    }
}

let p1 = Point { x: 0, y: 0 }
let p2 = Point { x: 3, y: 4 }
let dist = p1.distance(p2)  // 5.0
```

### Operator Overloading

```vj,pseudocode
struct Vector2 {
    x: float
    y: float

    func operator+(self: Vector2, other: Vector2) -> Vector2 {
        return Vector2 { x: self.x + other.x, y: self.y + other.y }
    }

    func operator*(self: Vector2, scalar: float) -> Vector2 {
        return Vector2 { x: self.x * scalar, y: self.y * scalar }
    }
}

let v1 = Vector2 { x: 1, y: 2 }
let v2 = Vector2 { x: 3, y: 4 }
let sum = v1 + v2  // Vector2 { x: 4, y: 6 }
```

An operator declaration is a struct method or an `impl Type` method with an
explicit first receiver parameter named `self`. VJ supports these overloadable
spellings:

- Unary: `-`, `!`, `~`.
- Binary: `+`, `-`, `*`, `/`, `%`, `**`, `==`, `!=`, `<`, `>`, `<=`, `>=`,
  `&`, `|`, `^`, `<<`, and `>>`.
- Index read: `operator[](self: Owner, index: IndexType) (unavailable) -> ValueType`.

Unary operators take exactly `self`; binary and index operators take `self`
plus one operand. Operator parameters cannot be defaulted or variadic, and an
operator must declare its return type. `!` and all comparison operators return
`bool`. An overloaded index expression is read-only until VJ defines a separate
index-set contract.

Each owner may declare at most one method for a given operator spelling. VJ does
not select operators by arity or parameter type, so a type cannot declare both
unary and binary `-`. Assignment, compound assignment, `++`, `--`, `&&`, `||`,
`??`, `?:`, `?.`, and range operators are not overloadable. In particular,
`&&` and `||` retain language-defined short-circuit evaluation. Compound
assignment on a struct with an overloaded binary operator is rejected; write
the binary expression and assignment separately so mutation remains explicit.

Operator lookup requires a concrete struct receiver. Nullable and union values
must be narrowed to the struct type before use; VJ does not distribute operator
lookup across nullable or union members.

Operator lookup follows the receiver type across imports and generic
instantiation. The selected method has the same module link identity and ABI in
VM and native builds; importing a type does not copy or rename its operator.

Fields may be declared `pub readonly name: Type = value`. A readonly field can
be initialized and read but cannot be assigned after construction. `operator`
methods retain operator metadata through parsing, semantic checking, formatting,
and VM/native execution. `get`, `set`, `new`, and `delete` remain contextual
function/member names after `func` or `.`, but accessor declarations, struct or
interface `static` members, and expression-level `new`/`delete` are reserved and
rejected before code generation. They have no active semantic or runtime owner.

### Generic Structs

```vj,pseudocode
struct Box<T> {
    value: T
}

struct Pair<K, V> {
    key: K
    value: V
}

let intBox = Box<int> { value: 42 }
let pair = Pair<string, int> { key: "age", value: 25 }
```

---

## Pattern Matching

### Match Expression

```vj,pseudocode
match value {
    0 => println("Zero"),
    1 => println("One"),
    2..10 => println("Small"),
    10..=20 => println("Medium"),
    _ => println("Other")
}

// As expression
let description = match status {
    200 => "OK",
    404 => "Not Found",
    500 => "Server Error",
    _ => "Unknown"
}
```

### Tuple, Array, and OR Patterns

```vj,pseudocode
match value {
    (left, right) => left + right,
    [head, ...rest] => head,
    0 | 1 | 2 => 0,
    _ => -1
}
```

A parenthesized single pattern such as `(value)` is grouping, not a one-element
tuple. Array rest bindings use `...name`, must appear last, and may appear only
once. Range endpoints are literals; `..` excludes the upper endpoint and `..=`
includes it.

### Struct Patterns

```vj,pseudocode
match point {
    Point { x: 0, y: 0 } => println("Origin"),
    Point { x: 0, y } => println("On Y axis at ${y}"),
    Point { x, y: 0 } => println("On X axis at ${x}"),
    Point { x, y } => println("At (${x}, ${y})")
}
```

### Enum Payload Patterns

```vj,pseudocode
enum Message {
    Empty,
    Text(string),
    Pair(int, int),
    Http { status: int, body: string }
}

match message {
    Message::Empty => 0,
    Message::Text(text) => text.length,
    Message::Pair(left, right) => left + right,
    Message::Http { status, body } => status
}
```

Payload variants are constructors with declaration-derived parameter types.
Tuple payload patterns compare every payload position. Struct payload patterns
preserve the outer variant tag and then compare or bind named payload fields.
Matching only a literal subset such as `Message::Pair(1, 2)` does not exhaust
the complete `Message::Pair` variant.

### Guard Clauses

```vj,pseudocode
match number {
    n if n < 0 => println("Negative"),
    n if n == 0 => println("Zero"),
    n if n > 0 => println("Positive"),
    _ => unreachable()
}
```

---

## Error Handling

The parser and legacy IR/bytecode emitters retain `try`/`catch`/`finally`
handling. The selected `component-runtime` checked CFG currently rejects
`STMT_TRY`, so this legacy syntax example does not establish support in ordinary
source or checked-artifact execution. See the
[component exception boundary](../design/vj-component-exception-control-flow.md).

### Try-Catch

Catch parameters deliberately use an identifier binding rather than the general
pattern grammar:

```ebnf
catchClause = "catch" "(" identifier [ ":" typeName ] ")" block ;
```

Array, tuple, struct, variant, OR, range, guard, wildcard, and rest patterns are
not valid catch parameters. Catch dispatch is selected by the optional exception
type annotation; destructuring the caught value must be done explicitly inside
the catch block.

```vj,pseudocode
try {
    let result = risky_operation()
    println(result)
} catch (e: Error) {
    println("Error: ${e.message}")
} finally {
    cleanup()
}
```

### Throwing Errors

```vj,pseudocode
func divide(a: int, b: int) -> int {
    if b == 0 {
        throw Error("Division by zero")
    }
    return a / b
}
```

### Error Types

```vj,pseudocode
struct FileError {
    message: string
    path: string
}

func readFile(path: string) -> string | FileError {
    if !fileExists(path) {
        return FileError { 
            message: "File not found", 
            path: path 
        }
    }
    // ...
}
```

---

## Modules and Imports

### Module Declaration

```vj,pseudocode
// math.vj
export func add(a: int, b: int) -> int {
    return a + b
}

export const PI = 3.14159

func internalHelper() {
    // Not exported, only visible within module
}
```

`mod` is an inline namespace declaration, not a file import. Module bodies may
contain declarations and nested modules; access their members with `::`:

```vj,pseudocode
mod math {
    func add(left: int, right: int) -> int { return left + right }
    mod nested {
        func twice() -> int { return 8 }
    }
}

let total = math::add(2, 3)
let fixed = math::nested::twice()
```

### Importing

```vj,pseudocode
// Named imports
import { PI, sqrt } from "std.math"

// Named imports with aliases
import { len as stringLength } from "std.string"

// Module alias import (canonical namespace binding)
import math from "std.math"

// Side-effect-only import
import "std.json"

func main() {
    println(PI)
    println(sqrt(16.0))
    println(stringLength("Hello"))
    println(math.sqrt(9.0))
}
```

VJ has two canonical binding forms: named imports and module-alias imports.
Use `import name from path` when the module should be accessed through a
namespace binding. Side-effect-only imports are also supported. Bare qualified
imports and `import * as name from path` remain parser-compatible legacy forms,
but are not canonical VJ source and must not be used in new examples or APIs.
The `use` keyword is reserved for possible future language work, but `use ...`
and `pub use ...` declarations are currently rejected. Re-export imported symbols with `export { name } from
"module"`, `export * from "module"`, or `export * as alias from "module"`.

### Exporting

VJ has five canonical export forms:

```vj,pseudocode
export fn identity<T>(value: T) -> T { return value }
export { localName, otherName as publicName }
export { sourceName as publicName } from "./source"
export * from "./source"
export * as sourceNamespace from "./source"
```

Declaration exports support functions (`func` or `fn`), structs, enums,
interfaces, type aliases, and variable declarations including constants. A
local named export is an explicit public boundary and may expose an otherwise
private local declaration. A named re-export can only select names already
exported by its source module; it cannot expose private dependency declarations.

Named export lists must contain at least one item. VJ rejects bare
`export name`, `export default`, and attempts to export imports, modules, impl
blocks, macros, or executable statements. Duplicate public names from named,
namespace, or export-all declarations are errors unless repeated export-all
paths resolve to the identical originating symbol.

### Module Organization

```
project/
├── main.vj
├── math/
│   ├── mod.vj      // Module entry point
│   ├── vector.vj
│   └── matrix.vj
└── utils/
    ├── mod.vj
    └── string.vj
```

---

## Concurrency

VJ provides an explicit library-level task API through
[`std.task`](vj-task-api.md) (opaque handles, owner-controlled queue pumping,
bounded observation, cancellation, and explicit close).

Accepted language surface (`VJLANG-PROP-2026-07-31-async-await`) adds keywords
`async` and `await`.

**Hard rule:** usage must stay consistent with **Node.js** `async`/`await`
(declare `async`, sequential `await`, ordinary `if`/`for`/`try`, suspend at
`await`, libuv-driven completion). See
`docs/plan/vj-language-async-await-contract-2026-07-31.md` §0. Not a Web
Promise identity.

**Claim wall (§0.1 / §0.2):** the **product** `async`/`await` model is
**Promise + nextTick / microtask / macrotask (libuv)** queues (Node-aligned).
`async f()` returns a Promise (`fromAsyncBody`); `await` lowers to
`promise.awaitValue` and resumes via microtask/Promise jobs. A private native
host fiber may exist under the hood for C-stack park; it is **not** the
language async model and must not be documented as Node mechanism identity.
See `docs/plan/vj-language-async-await-contract-2026-07-31.md` §8–§9.

Calling an `async` function returns a Promise immediately. Inside an
`async` body, `await` parks the activation and resumes when the Promise
settles (libuv macrotasks drive timers/IO). Prefer Node-like `async main`
rather than sync `task.waitFor` ceremony around the pipeline.

```vj,pseudocode
import task from "std.task"

async func delayedOne() -> int {
    let timer = task.timer(20)
    let value = await timer
    task.close(timer)
    return value as int
}

async func main() -> int {
    let first = await delayedOne()
    assert((first as int) == 1)
    return 0
}
```

See the [VJ Promise API reference](vj-promise-api.md) for `std.promise` and the
[VJ Task API reference](vj-task-api.md) for explicit task-handle ownership.
Channels and actor syntax remain outside this contract. Mechanism gate:
`make check-vj-async-await-nodejs-mechanism`.

---

## Macros and Metaprogramming

### Compile-Time Evaluation

```vj,pseudocode
const COMPILED_LIMIT: int = comptime (6 * 7)
let values = comptime [1 + 2, comptime (4 * 5), 7]
let pair = comptime ((6, "tuple"))
let config = comptime ({ retries: 2 + 1, enabled: true })
```

The executable comptime contract is expression-only and side-effect-free.
Supported values are integers, floats, booleans, strings, null, arrays, tuples,
and untyped objects whose children are also compile-time values. Pure grouping,
unary operations, binary operations, and nested `comptime` expressions are
evaluated before runtime IR is emitted. Tuple and object shapes are preserved
rather than converted to arrays.

Runtime identifiers, function calls, mutation, I/O, imports, and other side
effects are rejected with a `comptime evaluation failed` diagnostic. Although
the parser retains `comptime { ... }` for future language work, expression
blocks and statement blocks currently fail semantic analysis explicitly;
control flow such as `if`, `for`, and `while` is therefore not supported inside
comptime. No comptime node is silently executed or discarded by runtime IR.

Comptime evaluation has no independent cache or hidden process state. Its
materialized result belongs to the compiling module arena and is invalidated by
the normal module source/dependency content hash, so watch-mode rebuilds cannot
reuse a value from a stale source graph.

### Macros

```vj,pseudocode
macro twice(value) { value + value }
macro bundle(left, right) {
    ({ total: @twice(left), values: [left, right] })
}

let result = @bundle(3, 4)
```

VJ language macros are module-local, expression-only AST transforms. Arguments
are parsed expressions and are structurally cloned for every parameter use, so
`@twice(1 + 2)` expands as two complete `1 + 2` subtrees rather than textual
token replacement. Expansion runs after parsing and before name resolution and
type checking; nested macro calls are expanded recursively. Arrays, tuples,
objects, calls, lambdas, match expressions, generics, and pure comptime output
remain ordinary AST after substitution.

A macro body must contain exactly one expression. Statement bodies,
declaration-producing macros, duplicate parameters, wrong arity, undefined
macros, and recursive expansion beyond the 100-active-expansion limit are
compile errors. Templates are closed over their parameters: a bare identifier
must be a macro parameter or a lexical lambda/match binding. Pass external
values and callables explicitly as macro arguments rather than capturing a
caller or provider-module binding. Language macro declarations are not runtime
declarations and cannot be imported,
re-exported, or decorated. Preprocessor `#define` macros are a separate earlier
token phase and do not share this namespace. Preprocessor replacement text is
lexed before parsing, so a function-like `#define` may produce ordinary VJ
syntax including `@name(...)`; that resulting call is then expanded as a
language macro. Conversely, the identifier in `macro name(...)` and
`@name(...)` is protected from preprocessor replacement, so a `#define name`
does not rename or invoke a language macro. Preprocessor definitions never
become semantic symbols, imports, or exports.

### At-sign syntax

`@name(...)` is the language macro call syntax. Declaration decorators such
as `@deprecated`, `@inline`, `@test`, and framework-style `@route(...)` are not
part of the VJ language and are rejected consistently. Documentation metadata
continues to use tags inside `///` comments; those tags are not language syntax.

---

## Standard Library Overview

### Core Modules

| Module | Description |
|--------|-------------|
| Global I/O | Input/output operations (print, println, eprint, eprintln, flush, clear, readln) |
| `std.string` | String manipulation |
| `std.array` | Array utilities |
| `std.math` | Mathematical functions, seeded PRNG (`seed`, `random`, `randomInt`) |
| `std.time` | Date and time |
| `std.json` | JSON parsing/serialization and typed object helpers |
| `std.jsonValue` | Product JSON wire types (`JsonValue`, `JsonValueOrNull`, `fromAny`) |
| `std.env` | Process environment get/set |
| `std.args` | Argv snapshot via `args()`; declarative parse/help, nested subcommands, and short clusters (`parserCreate` / `parse` / `addCommand`) |
| `std.log` | Structured logging levels/fields/redaction over console and capture sinks |
| `std.collections` | Typed map/set handles; iterate with `typedMapEntries` / `typedSetValues` + `for-in` (no Map/Set for-in syntax) |
| `std.path` | Lexical path normalize/join/startsWith plus filesystem-aware `resolveWithin`/`resolveSymlinks` |
| `std.fs` | Whole-file operations plus opaque binary file/directory handles (`open`, chunk I/O, seek/tell/eof, incremental directory reads, idempotent `close`) |
| `std.bytes` | First-class binary byte buffers (`fromString`, `fromBase64`, `fromHex`, `alloc`, `len`, `get`, `set`, `slice`, `concat`, `equals`, `toString`, `toBase64`, `toHex`, `isBytes`) |
| `std.process` | Argv-only child process spawn/run/wait/close; current-process `exit` |
| `std.socket` | Opaque TCP/UDP transport handles (HTTP remains a library layer) |
| `std.db` | SQLite in-tree backend; connections, queries, result ownership, explicit pool lifecycle, prepared statements. PostgreSQL/MySQL are ecosystem Driver SPI packages, not language TODOs |
| `std.task` | Opaque task handles; `spawn` / opt-in `spawnOpts(..., closeOnCancel, closeFiles)`; see [`vj-task-api.md`](vj-task-api.md) |
| `std.gc` | Read-only GC diagnostics; see [`vj-runtime-observability.md`](vj-runtime-observability.md) |
| `std.http` | HTTP client/server |
| `std.regex` | Regular expressions |
| `std.crypto` | Cryptographic functions (`uuid`, `nanoid`, `randomBytes`) |

### Built-in Functions

```vj,pseudocode
println(value)              // Print with newline
print(value)                // Print without newline
assert(condition)           // Runtime assertion
panic(message)              // Abort with message
```

`typeof`, `instanceof`, `new`, `delete`, and `sizeof` are not part of the
current executable built-in function surface.

---

## Appendix

### Future Keyword Candidates

The following words are not currently reserved and remain legal identifiers.
They are listed only as possible future language-design candidates; adding a
feature requires an explicit lexer/parser/semantic contract and migration plan.
```
abstract    class       extends     final        implements
native      package     private     protected    public
synchronized virtual    volatile
with        yield
```

VJ currently models interface conformance as `impl Interface for Type`; it does
not support `extends` or `implements` declarations. A struct method requires an
explicitly typed first receiver parameter (`self: OwnerType`), and `this` is
available inside that method as its receiver alias. `super` is a keyword only
for the `pub(super)` visibility form and is not an expression.

### Operator Precedence

| Precedence | Operators | Associativity |
|------------|-----------|---------------|
| 1 (highest) | `()` `[]` `.` | Left |
| 2 | `!` `~` `++` `--` (unary) | Right |
| 3 | `**` | Right |
| 4 | `*` `/` `%` | Left |
| 5 | `+` `-` | Left |
| 6 | `<<` `>>` | Left |
| 7 | `<` `<=` `>` `>=` | Left |
| 8 | `==` `!=` | Left |
| 9 | `&` | Left |
| 10 | `^` | Left |
| 11 | `\|` | Left |
| 12 | `&&` | Left |
| 13 | `\|\|` | Left |
| 14 | `? :` | Right |
| 15 (lowest) | `=` `+=` `-=` etc. | Right |

Safe navigation `?.`, null coalescing `??`, and Elvis `?:` are executable with
JS-style nullish semantics (only `null`/`undefined` trigger the fallback; `0`,
`false`, and `""` do not). Expression ranges `..` / `..=` remain reserved
outside for-in contexts until general range values are defined. Range patterns
inside `match` are a separate implemented pattern feature.

### Escape Sequences

| Sequence | Meaning |
|----------|---------|
| `\\` | Backslash |
| `\'` | Single quote |
| `\"` | Double quote |
| `\n` | Newline |
| `\r` | Carriage return |
| `\t` | Tab |
| `\0` | Null character |
| `\xHH` | Hex byte |
| `\uHHHH` | Unicode code point |

---

*Last updated: January 2026*
*VJ Language Version: 1.0.0*
