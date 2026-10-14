# Type System Reference

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> Complete reference for VJ's type system including primitives, compounds, aliases, generics, and type expressions.

## Primitive Types

| Type | Description | Example |
|------|-------------|---------|
| `int` | 64-bit signed integer | `42`, `-7`, `0xFF` |
| `float` | 64-bit floating point | `3.14`, `-0.5`, `1e10` |
| `bool` | Boolean | `true`, `false` |
| `string` | UTF-8 string | `"hello"`, `"line\n"` |
| `void` | No value | *(function return type)* |
| `null` | Null value | `null` |
| `any` | Any type | *(for interop/dynamic code)* |
| `never` | Never returns | *(diverging functions)* |

---

## Variable Declarations

```vj
let x = 42              // immutable, type inferred as int
let y: float = 3.14     // immutable, explicit type
let mut z = 0            // mutable
const MAX = 100          // compile-time constant
```

---

## Compound Types

### Arrays

```vj
let nums: [int] = [1, 2, 3]
let names = ["Alice", "Bob"]     // [string] inferred
let matrix: [[int]] = [[1, 2], [3, 4]]
```

### Structs

```vj
struct Point {
    x: float,
    y: float,
}

let p = Point { x: 1.0, y: 2.0 }
```

### Enums

```vj
enum Color {
    Red,
    Green,
    Blue,
}

enum Shape {
    Circle(float),               // tuple variant
    Rectangle(float, float),
    Named { name: string },      // struct variant
}

let c = Color::Red
let s = Shape::Circle(5.0)
```

---

## Type Aliases

Create named aliases for complex types:

```vj
type IntList = [int]
type Callback = (int, int) -> int
type Result<T, E> = T | E
```

### Generic Type Aliases

```vj
type Pair<A, B> = { first: A, second: B }
type Handler<T> = (T) -> void
```

---

## Nullable Types

Append `?` to make a type nullable:

```vj
let name: string? = null
let value: int? = 42

fn find(id: int) -> string? {
    if id == 0 {
        return null
    }
    return "found"
}
```

---

## Union Types

Combine types with `|`:

```vj
type StringOrInt = string | int

fn process(value: string | int) {
    match value {
        string(s) => print("String: " + s),
        int(n) => print("Number: " + to_string(n)),
    }
}
```

---

## Function Types

Function types describe callable signatures:

```vj
type BinaryOp = (int, int) -> int
type Predicate = (int) -> bool
type Action = () -> void

fn apply(f: (int) -> int, x: int) -> int {
    return f(x)
}
```

---

## Pointer and Reference Types

```vj
type BytePtr = *byte       // raw pointer
type IntRef = &int          // reference
```

---

## Generics

### Generic Functions

```vj
fn identity<T>(x: T) -> T {
    return x
}

fn swap<T>(a: T, b: T) -> (T, T) {
    return (b, a)
}
```

### Generic Structs

```vj,pseudocode
struct Stack<T> {
    items: [T],
    size: int,
}

impl<T> Stack<T> {
    fn push(self, item: T) {
        self.items[self.size] = item
        self.size = self.size + 1
    }

    fn pop(self) -> T {
        self.size = self.size - 1
        return self.items[self.size]
    }
}
```

### Constraints

Restrict type parameters with interface constraints:

```vj
fn max<T: Comparable>(a: T, b: T) -> T {
    if a > b { return a }
    return b
}

fn sort<T: Comparable + Printable>(items: [T]) {
    // T must implement both Comparable and Printable
}
```

---

## Type Expressions Summary

| Syntax | Kind | Example |
|--------|------|---------|
| `int`, `string` | Primitive | `let x: int` |
| `MyStruct` | Named | `let p: Point` |
| `T` | Generic parameter | `fn f<T>(x: T)` |
| `List<int>` | Applied generic | `let l: List<int>` |
| `[int]` | Array | `let a: [int]` |
| `(A, B) -> R` | Function | `let f: (int) -> int` |
| `T?` | Nullable | `let x: int?` |
| `A \| B` | Union | `let v: int \| string` |
| `*T` | Pointer | `let p: *byte` |
| `&T` | Reference | `let r: &int` |

---

## Type Inference

VJ infers types when possible:

```vj
let x = 42           // int
let y = 3.14         // float
let s = "hello"      // string
let b = true         // bool
let arr = [1, 2, 3]  // [int]

let add = (a: int, b: int) => a + b  // (int, int) -> int
```

Type annotations are required for function parameters and recommended for public API return types.
