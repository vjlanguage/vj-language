# vjlanguage Type System

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Overview

vjlanguage features a **gradual type system** that combines the flexibility of dynamic typing with the safety of static typing. Type annotations are optional but encouraged for better tooling support and runtime performance.

**Version**: 1.2  
**Last Updated**: 2026-07-28  
**Status**: Active (post Hard-any / JsonValue wire surface)

**Honesty (VLDD-010):** Grammar-contract closure (`VJLANG-GRAMMAR-*`) is not
the same as design-defect closure. Ordered trust / DX holes are owned by
[`docs/plan/vj-language-design-defect-closure-plan-2026-07-27.md`](../plan/vj-language-design-defect-closure-plan-2026-07-27.md).
See especially hard-any, runtime-checked `as T`, strict bag fields, diagnostics
path/span, native dynamic ABI, and the IR `object` dynamic-tag lock below.

---

## Table of Contents

1. [Design Philosophy](#1-design-philosophy)
2. [Primitive Types](#2-primitive-types)
3. [Composite Types](#3-composite-types)
4. [Type Annotations](#4-type-annotations)
5. [Type Inference](#5-type-inference)
6. [Nullable Types](#6-nullable-types)
7. [Generic Types](#7-generic-types)
8. [Struct Types](#8-struct-types)
9. [Enum Types](#9-enum-types)
10. [Interface Types](#10-interface-types)
11. [Function Types](#11-function-types)
12. [Type Aliases](#12-type-aliases)
13. [Type Compatibility](#13-type-compatibility)
14. [Type Operators](types.md) (retained section unavailable: `14-type-operators`)
15. [Future Extensions](types.md) (retained section unavailable: `15-future-extensions`)
- [Appendix A: Type System Summary Table](types.md) (retained section unavailable: `appendix-a-type-system-summary-table`)
- [Appendix B: Quick Reference](types.md) (retained section unavailable: `appendix-b-quick-reference`)
- [Appendix C: Implementation Architecture](types.md) (retained section unavailable: `appendix-c-implementation-architecture`)

---

## 1. Design Philosophy

### 1.1 Goals

- **Gradual Typing**: Start without types, add them as needed
- **Type Safety**: Catch errors at compile time when types are provided
- **Type Inference**: Minimize boilerplate with smart inference
- **Expressiveness**: Support modern type patterns (generics, unions, etc.)
- **Interoperability**: Easy interaction with untyped code

### 1.2 Key Principles

1. **Optional annotations at the boundary**: inference is available for local
   values and concrete initializers, but an unresolved inference state is not
   silently promoted to `any`; use an explicit `any` when dynamic behavior is
   intended.
2. **Sound by default**: Typed code guarantees type safety
3. **Inference-first**: The compiler infers types whenever possible
4. **Explicit over implicit**: Type coercion is minimal and explicit

---

## 2. Primitive Types

### 2.1 Numeric Types

| Type | Description | Size | Range/Precision |
|------|-------------|------|-----------------|
| `int` | Signed integer | 64-bit | -2^63 to 2^63-1 |
| `int8` | Signed 8-bit | 8-bit | -128 to 127 |
| `int16` | Signed 16-bit | 16-bit | -32,768 to 32,767 |
| `int32` | Signed 32-bit | 32-bit | -2^31 to 2^31-1 |
| `int64` | Signed 64-bit | 64-bit | -2^63 to 2^63-1 |
| `uint` | Unsigned integer | 64-bit | 0 to 2^64-1 |
| `uint8` | Unsigned 8-bit | 8-bit | 0 to 255 |
| `uint16` | Unsigned 16-bit | 16-bit | 0 to 65,535 |
| `uint32` | Unsigned 32-bit | 32-bit | 0 to 2^32-1 |
| `uint64` | Unsigned 64-bit | 64-bit | 0 to 2^64-1 |
| `float` | Floating-point | 64-bit | IEEE 754 double |
| `float32` | 32-bit float | 32-bit | IEEE 754 single |
| `float64` | 64-bit float | 64-bit | IEEE 754 double |

```vj
let age: int = 25
let count: uint = 1000
let pi: float = 3.14159
let byte_val: uint8 = 255
```

### 2.2 Boolean Type

| Type | Description | Values |
|------|-------------|--------|
| `bool` | Boolean | `true`, `false` |

```vj
let isActive: bool = true
let hasPermission = false  // Inferred as bool
```

### 2.3 String Type

| Type | Description | Encoding |
|------|-------------|----------|
| `string` | Unicode string | UTF-8 |
| `char` | Single character | Unicode code point |

```vj
let name: string = "Alice"
let greeting = "Hello, World!"  // Inferred as string
let initial: char = 'A'
let emoji: char = '🚀'
```

### 2.4 Special Types

| Type | Description | Usage |
|------|-------------|-------|
| `void` | No value | Function return type |
| `any` | Top write type for non-JSON dynamic values | Accepts every value; **no** implicit `any→T`; **no** bare `.` / `?.` |
| `JsonValue` / `JsonValueOrNull` | Product JSON wire type (`std/jsonValue`) | `bool \| int \| float \| string \| object \| [JsonValue]` and `JsonValue?`; **no** implicit assign into concrete scalars; ingress via `jsonValue.fromAny` |
| `object` | Open JSON-shaped map | Anonymous `{...}`; field access allowed; subtype of `any`; field reads project as `unknown` and are **not** implicitly assignable to concrete `T` (VLDD-002 strict bags; require `as T` / typed helper) |

Narrowing:

```vj
import jsonValue from "std/jsonValue"
import json from "std/json"

let bag: jsonValue.JsonValueOrNull = jsonValue.fromAny(json.parseValue(text))
let o: object = bag as object   // or json.asObject(bag)
println((o.name as string))
let n: int = bag as int         // explicit cast required from JsonValue/any
```

Narrowing from bare `any` (non-JSON dynamic values):

```vj
let bag: any = parseValue(text)
let o: object = bag as object   // or json.asObject(bag)
println((o.name as string))
let n: int = bag as int         // explicit cast required from bare any
let rows: [object] = parseArray(text) as [object]
let count: int = o.n as int     // open-object fields also require as T
```

`as T` is a runtime-checked narrowing when the operand is dynamically shaped
(`any` / open bags / `[any]`-like sources, or any cast whose static types do not
already prove a no-op). Supported checkable targets for VLDD-001 / VLDD-011
include `object`, `int`, `string`, `bool`, `float`, `null`, arrays of those
element types (e.g. `as [object]` checks the outer array tag and each element),
named user `struct` values (typed-catch / `vj_user_exception_type_id` identity),
and interface values (`as Interface`). A failed check throws
(`cast failed: expected …`) and exits nonzero; it does not silently reinterpret
the payload. Identity casts that are already proven at compile time
(`int as int`, `object as object`) remain a no-op.
Callable-literal recovery on open objects remains an explicit residual; field reads still project as `unknown` and never soften scalar `any→T`.

#### IR / runtime representation (VLDD-005 — locked)

Semantic `TYPE_OBJECT` is **not** a separate machine type. Locked contract:

| Layer | Representation |
| --- | --- |
| Semantic | `TYPE_OBJECT` (open bag; subtype of `any`; field access allowed) |
| IR | Lowers to `IR_TYPE_ANY` (same boxed `VjValue` bits as `any`) |
| VM | Object/JSON tags on NaN-box values (`VJ_TAG_OBJECT` / JSON wrappers) |
| Native | Dyn-object handles + the same tagged-bit ABI; field get/set by name |

Do not invent a parallel `IR_TYPE_OBJECT` ABI unless a later owner task revises
this contract with VM+native fixtures. Product claims about open bags must say
“dynamic tagged value,” not “first-class distinct machine object type.”

#### Typed errors (VLDD-009 — bounded parity)

Registered thrown identities in the product slice behave the same on VM and
native for: `string`, `int`, `bool`, `float`, `array`, and user struct / typed
catch forms covered by `tests/misc/testTypedCatch*`. Shared fixture:
`tests/misc/testTypedErrorAbiParityMatrix.vj`.

Opaque external / FFI pointers are **non-owning and opaque**: they are not
typed product error identities and must not be silently treated as catchable
`Error` objects. Catch them only if explicitly wrapped into a registered VJ
value identity. Negative fixture (VLDD-009):
`test_native_runtime_async_untyped_external_error_opaque` in
`tests/runtime/test_native_runtime_strings.cpp`.

Empty array literals without an expected type are `[unknown]` and refine through
`push` / assignment / call expected context (VLDD-007); with an expected `[T]`
they adopt that element type. Open `[unknown]` collectors may adopt `[T]` in
those contexts; this is container refinement, not scalar unknown→T.
```vj
func logMessage(msg: string) -> void {
    println(msg)
}

func processAny(value: any) {
    // Can be any type
}

func fail(msg: string) -> never {
    throw Error(msg)
}
```

---

## 3. Composite Types

### 3.1 Array Types

Arrays are ordered collections of elements of the same type.

```vj
// Array type syntax: [ElementType]
let numbers: [int] = [1, 2, 3, 4, 5]
let names: [string] = ["Alice", "Bob", "Charlie"]

// Multi-dimensional arrays
let matrix: [[int]] = [[1, 2], [3, 4], [5, 6]]

// Empty array with type
let empty: [float] = []
```

### 3.2 Dynamic Object Values

VJ does not currently expose map or set literal types. The `{ key: value }`
form is an open dynamic value of type `object` (a subtype of `any`). Access it
through fields/indexes, `std.object` CRUD helpers, or `std.json` wire APIs.
Typed structs use the separate `Type { ... }` form. Map/set containers remain
future collection surfaces and must not be represented by `{K: V}` or `{T}`
annotations in active VJ code.

```vj
let config: object = {
    port: 8080,
    debug: true,
    name: "MyApp",
}
let port = config.port
let asAny: any = config
```

### 3.3 Tuple Types

Tuples are fixed-length arrays with potentially different element types.

```vj
// Tuple type syntax: (Type1, Type2, ...)
let point: (int, int) = (10, 20)
let record: (string, int, bool) = ("Alice", 30, true)

// Destructuring
let (x, y) = point
let (name, age, active) = record
```

### 3.4 Map and Set Status

Map and set types are not active VJ syntax. Do not use `{KeyType: ValueType}`
or `{ElementType}` as type annotations; those spellings are reserved for
future collection design and are rejected by the current language contract.

---

## 4. Type Annotations

### 4.1 Variable Annotations

```vj
// Explicit type annotation
let x: int = 42

// Type inferred from initializer
let y = 42  // y is int

// Mutable variable
let mut counter: int = 0

// Constant (immutable by default)
const PI: float = 3.14159
```

### 4.2 Function Annotations

```vj
// Full type annotations
func add(a: int, b: int) -> int {
    return a + b
}

// Return type inferred
func multiply(a: int, b: int) {
    return a * b  // Returns int
}

// No annotations (fully dynamic)
func process(data) {
    return data.value
}
```

### 4.3 Parameter Defaults

```vj
func greet(name: string, greeting: string = "Hello") -> string {
    return greeting + ", " + name
}

greet("Alice")           // "Hello, Alice"
greet("Bob", "Hi")       // "Hi, Bob"
```

---

## 5. Type Inference

vjlanguage uses **bidirectional type inference** to determine types from context.

### 5.1 Inference from Initializers

```vj
let x = 42          // x: int
let pi = 3.14       // pi: float
let name = "Alice"  // name: string
let active = true   // active: bool
let items = [1, 2]  // items: [int]
```

### 5.2 Inference from Usage

```vj
func double(x) {
    return x * 2  // x inferred as numeric
}

let result = double(5)  // result: int
```

### 5.3 Inference Propagation

```vj
import array from "std.array"

let numbers = [1, 2, 3]
let mut doubled: [int] = []
for value in numbers {
    doubled = array.push(doubled, value * 2)
}
// doubled: [int]

let first = numbers[0]  // first: int
```

### 5.4 When Inference Fails

When the compiler cannot infer a type, it retains an internal `unknown` state
until an expected context resolves it or reports a diagnostic:

```vj
let x  // Error: cannot infer type without initializer
let y: int  // OK: explicit type, can be assigned later

`unknown` is not a public annotation and is never an implicit bridge to a
concrete type. The complete value/type boundary, including `any`, `object`,
`JsonValue`, nullable values, structs, enums, interfaces, and unions, is frozen
in [`vj-language-value-type-boundary-2026-07-29.json`](../plan/vj-language-value-type-boundary-2026-07-29.json).

The supported composition subset for generics, constraints, interfaces and
`impl`, function types, enum payloads, pattern matching, and operator
overloads is frozen in
[`vj-language-type-composition-contract-2026-07-29.json`](../plan/vj-language-type-composition-contract-2026-07-29.json).
That matrix is intentionally finite: unsupported combinations are part of the
language contract until a new owner task proves a product need.
```

---

## 6. Nullable Types

### 6.1 Nullable Type Modifier

Use `?` suffix to make a type nullable (can hold `null`).

```vj
let name: string? = null       // Can be string or null
let age: int? = 25             // Can be int or null
let data: [int]? = null        // Nullable array
```

### 6.2 Non-Nullable Assertion

Use `!` to assert that a nullable value is not null.

```vj
let name: string? = getName()

// Assert non-null (throws if null)
let length = name!.length

// Safe: will throw at runtime if null
println(name!)
```

### 6.3 Null Coalescing

Use `??` for default values.

```vj
let name: string? = null
let displayName = name ?? "Anonymous"  // "Anonymous"

let count: int? = getCount()
let total = count ?? 0
```

### 6.4 Optional Chaining

Use `?.` for safe member access.

```vj
let user: User? = findUser(id)

// Safe access - returns null if user is null
let email = user?.email
let city = user?.address?.city

// Safe method call
user?.sendNotification()
```

### 6.5 Null Checks

```vj
let value: int? = getValue()

if value != null {
    // value is narrowed to int here
    println(value + 1)
}

// Guard clause
func process(data: Data?) {
    if data == null {
        return
    }
    // data is narrowed to Data here
    data.process()
}
```

---

## 7. Generic Types

### 7.1 Generic Functions

```vj
func identity<T>(value: T) -> T {
    return value
}

let x = identity(42)       // T = int, x: int
let s = identity("hello")  // T = string, s: string
```

### 7.2 Generic Structs

```vj
struct Box<T> {
    value: T;
    
    func get() -> T {
        return this.value
    }
    
    func set(newValue: T) {
        this.value = newValue
    }
}

let intBox = Box<int>{ value: 42 }
let strBox = Box<string>{ value: "hello" }
```

### 7.3 Generic Constraints

```vj
// T must implement Comparable interface
func max<T: Comparable>(a: T, b: T) -> T {
    return a > b ? a : b
}

// Multiple constraints
func process<T: Serializable & Cloneable>(item: T) {
    // T must implement both interfaces
}
```

### 7.4 Generic Type Inference

```vj
func pair<A, B>(first: A, second: B) -> (A, B) {
    return (first, second)
}

// Types inferred from arguments
let p = pair(1, "hello")  // p: (int, string)
```

---

## 8. Struct Types

### 8.1 Basic Structs

```vj
struct Point {
    x: float;
    y: float;
}

let origin = Point{ x: 0.0, y: 0.0 }
let p = Point{ x: 10.0, y: 20.0 }
```

### 8.2 Structs with Methods

```vj
struct Rectangle {
    width: float;
    height: float;
    
    func area() -> float {
        return this.width * this.height
    }
    
    func perimeter() -> float {
        return 2 * (this.width + this.height)
    }
    
    func scale(factor: float) -> Rectangle {
        return Rectangle{
            width: this.width * factor,
            height: this.height * factor
        }
    }
}

let rect = Rectangle{ width: 10.0, height: 5.0 }
println(rect.area())      // 50.0
println(rect.perimeter()) // 30.0
```

### 8.3 Default Field Values

```vj
struct Config {
    host: string = "localhost";
    port: int = 8080;
    debug: bool = false;
}

let config1 = Config{}                    // Uses all defaults
let config2 = Config{ port: 3000 }        // Override port only
let config3 = Config{ debug: true }       // Override debug only
```

### 8.4 Struct Inheritance (Future)

```vj
// Note: Struct composition is preferred over inheritance

struct Animal {
    name: string;
}

struct Dog {
    animal: Animal;  // Composition
    breed: string;
}

// Access: dog.animal.name
```

---

## 9. Enum Types

### 9.1 Simple Enums

```vj
enum Color {
    Red,
    Green,
    Blue
}

let primary: Color = Color.Red
```

### 9.2 Enums with Values

```vj
enum HttpStatus {
    OK = 200,
    Created = 201,
    BadRequest = 400,
    NotFound = 404,
    InternalError = 500
}

let status: HttpStatus = HttpStatus.OK
let code: int = status as int  // 200
```

### 9.3 String Enums

```vj
enum Direction {
    North = "N",
    South = "S",
    East = "E",
    West = "W"
}

let dir: Direction = Direction.North
let abbrev: string = dir as string  // "N"
```

### 9.4 Pattern Matching with Enums (Future)

```vj
match status {
    HttpStatus.OK => println("Success")
    HttpStatus.NotFound => println("Not found")
    HttpStatus.InternalError => println("Server error")
    _ => println("Other status")
}
```

---

## 10. Interface Types

### 10.0 Product boundary (VLDD-008 — locked)

Sealed product story for interfaces today:

| Capability | Status |
| --- | --- |
| `interface` + `impl Interface for Struct` | Executable |
| Struct → interface value (typed binding / parameter) | Executable (compile-time impl synthesis → vtable fat pointer) |
| Method call on interface receiver | Executable (VM + native dispatch) |
| Cross-module interface return / call | Executable |
| Interface → `any` | Allowed (dynamic tagged value) |
| `any` → interface | Requires runtime-checked `as Interface` (hard-any; no soft reopen) |
| Implicit OO inheritance / `new` / duck typing without `impl` | Out of product claims |

Unsupported conversions must fail with a clear diagnostic or runtime cast error.
Do not claim full OO or automatic interface discovery beyond `impl` synthesis.

### 10.1 Basic Interfaces

```vj
interface Printable {
    func print() -> string;
}

struct Document {
    title: string
    content: string
}

impl Printable for Document {
    func print(self: Document) -> string {
        return self.title
    }
}

let doc: Printable = Document { title: "Hello", content: "World" }
let bag: any = doc
let again: Printable = bag as Printable
```

### 10.2 Interface Extension

```vj
interface Serializable {
    func toJSON() -> string;
    func fromJSON(json: string);
}

interface Persistable: Serializable {
    func save();
    func load();
}
```

### 10.3 Generic Interfaces

```vj
interface Container<T> {
    func add(item: T);
    func remove(item: T) -> bool;
    func contains(item: T) -> bool;
    func size() -> int;
}

struct Stack<T>: Container<T> {
    items: [T] = [];
    
    func add(item: T) {
        this.items.push(item)
    }
    
    func remove(item: T) -> bool {
        // Implementation
    }
    
    func contains(item: T) -> bool {
        // Implementation
    }
    
    func size() -> int {
        return this.items.length
    }
}
```

---

## 11. Function Types

### 11.1 Function Type Syntax

```vj
// Function type: func(ParamTypes) -> ReturnType
type BinaryOp = func(int, int) -> int
type Predicate<T> = func(T) -> bool
type Callback = func() -> void
```

### 11.2 Higher-Order Functions

```vj
func apply(f: func(int) -> int, x: int) -> int {
    return f(x)
}

let double = (x: int) -> x * 2
let result = apply(double, 5)  // 10
```

### 11.3 Lambda Expressions

```vj
// Full syntax
let add = (a: int, b: int) -> int {
    return a + b
}

// Expression body (single expression)
let multiply = (a: int, b: int) -> a * b

// Type inference
let square = x -> x * x  // x inferred from usage

// No parameters
let greeting = () -> "Hello!"
```

---

## 12. Type Aliases

### 12.1 Simple Aliases

```vj
type UserId = int
type Email = string
type Point2D = (float, float)

let id: UserId = 12345
let email: Email = "user@example.com"
let pos: Point2D = (10.0, 20.0)
```

### 12.2 Complex Aliases

```vj
type Handler = func(Request) -> Response
type Headers = object   // open string-key bags use `object` (no `{K:V}` map type yet)

let headers: Headers = {
    "Content-Type": "application/json"
}
```

`Result<T, E>` as a language-standard success/error product type is **not**
current syntax. Prefer typed `throw`/`catch` or an explicit union you define
yourself once ADT match is in your module. Do not copy unmarked
`Result<T, E>` examples from older drafts.

### 12.3 Recursive Types

```vj
type TreeNode = object  // or a named struct with `[TreeNode]` children

// Product JSON wire (current): use std/jsonValue — not a leading `null | …` alias.
// import jsonValue from "std/jsonValue"
// type Wire = jsonValue.JsonValue
// type WireOrNull = jsonValue.JsonValueOrNull   // JsonValue?
```

Leading `null | T` at type-alias sites is **not** a stable parser form; use
`T?` / `JsonValue?`.

---

## 13. Type Compatibility

### 13.1 Compatibility Levels

The type system defines five levels of compatibility, from least to most compatible:

| Level | Name | Description |
|-------|------|-------------|
| 0 | `COMPAT_NONE` | Types are incompatible |
| 1 | `COMPAT_EXPLICIT_CAST` | Requires explicit cast (may lose data) |
| 2 | `COMPAT_IMPLICIT_COERCE` | Implicit coercion (safe widening) |
| 3 | `COMPAT_SUBTYPE` | Source is subtype of target |
| 4 | `COMPAT_EXACT` | Types are exactly equal |

### 13.2 Structural vs Nominal Typing

vjlanguage supports both typing modes:

**Nominal Typing** (default for structs):
```vj
struct Point { x: float; y: float; }
struct Vector2D { x: float; y: float; }

// Not compatible - different names
let p: Point = Vector2D{ x: 1.0, y: 2.0 }  // Error!
```

**Structural Typing** (optional mode):
```vj
// With structural typing enabled:
struct Point { x: float; y: float; }
struct Vector2D { x: float; y: float; }

// Compatible - same structure
let p: Point = Vector2D{ x: 1.0, y: 2.0 }  // OK
```

### 13.3 Subtyping Rules

The type system defines a type lattice with `never` at the bottom and `any` at the top:

```
                    any (top)
                     │
    ┌────┬────┬──────┼──────┬────┬────┐
    │    │    │      │      │    │    │
   int float string bool  [T] func struct
    │    │
    └──┬─┘
       │
     never (bottom)
```

| Source Type | Target Type | Compatible? | Notes |
|-------------|-------------|-------------|-------|
| `int` | `float` | ✅ | Widening coercion |
| `float` | `int` | ❌ | Needs explicit cast |
| `T` | `T?` | ✅ | Nullable widening |
| `T?` | `T` | ❌ | Needs unwrap/assertion |
| `null` | `T?` | ✅ | Null to nullable |
| `never` | `T` | ✅ | Bottom type |
| `T` | `any` | ✅ | Top type |
| `any` | `T` | ❌ | Needs explicit cast |
| `[T]` | `[U]` | ✅* | Covariant if T <: U |
| `bool` | `int` | ✅ | true=1, false=0 |

### 13.4 Type Coercion

vjlanguage defines explicit coercion kinds:

| Coercion | From | To | Safe? | Implicit? |
|----------|------|-----|-------|-----------|
| `INT_TO_FLOAT` | `int` | `float` | ✅ | ✅ |
| `FLOAT_TO_INT` | `float` | `int` | ❌ | ❌ |
| `NULL_TO_NULLABLE` | `null` | `T?` | ✅ | ✅ |
| `TO_NULLABLE` | `T` | `T?` | ✅ | ✅ |
| `TO_ANY` | `T` | `any` | ✅ | ❌* |
| `FROM_ANY` | `any` | `T` | ❌ | ❌ |
| `BOOL_TO_INT` | `bool` | `int` | ✅ | ✅ |
| `INT_TO_BOOL` | `int` | `bool` | ❌ | ❌ |
| `NEVER_TO_ANY` | `never` | `T` | ✅ | ✅ |

*TO_ANY is safe but requires cast by default to discourage type erasure.

```vj
// Implicit: int to float
let x: float = 42  // OK

// Explicit: float to int (needs cast)
let y: int = 3.14 as int  // 3

// Explicit: string to int (needs parsing)
let z: int = parseInt("42")  // 42

// Nullable widening
let a: int = 5
let b: int? = a  // OK, implicit

// Nullable unwrap
let c: int? = 5
let d: int = c!  // Force unwrap (may panic)
let e: int = c ?? 0  // Default value
```

### 13.5 Function Subtyping

Function types follow **contravariant parameters** and **covariant return** rules:

```
(T1 -> R1) <: (T2 -> R2)  iff  T2 <: T1  and  R1 <: R2
```

```vj
// Animal -> Dog is subtype of Dog -> Animal
type AnimalHandler = func(Animal) -> void
type DogHandler = func(Dog) -> void

// A function that accepts any Animal can be used where
// a function that accepts only Dogs is expected
func handleAny(a: Animal) { /* ... */ }
let handler: DogHandler = handleAny  // OK
```

### 13.6 Array Covariance

Arrays are covariant in their element type:

```vj
// [int] is subtype of [float] because int <: float
let ints: [int] = [1, 2, 3]
let floats: [float] = ints  // OK (with element coercion)
```

### 13.7 Context-Specific Compatibility

Different contexts have different compatibility rules:

| Context | Description | Special Rules |
|---------|-------------|---------------|
| `ASSIGNMENT` | `let x: T = value` | Standard subtyping |
| `RETURN` | `return value` | Must match function return type |
| `ARGUMENT` | `func(value)` | Parameter contravariance |
| `BINARY_OP` | `a + b` | Numeric promotion allowed |
| `COMPARISON` | `a < b` | Same-type or numeric comparison |
| `EQUALITY` | `a == b` | Equatable types, null checks |
| `TERNARY` | `cond ? a : b` | Join of branch types |
| `CAST` | `value as T` | Explicit casts allowed; dynamic sources are runtime-checked (VLDD-001) |
| `CONDITION` | `if (cond)` | Must be bool |

### 13.8 Type Join and Meet

The type system computes common types using lattice operations:

**Join (Least Upper Bound)** - used for ternary, array literals:
```vj
join(int, float) = float
join(null, T) = T?
join(never, T) = T
join(T, any) = any
join([int], [float]) = [float]
```

**Meet (Greatest Lower Bound)** - used for type narrowing:
```vj
meet(int, float) = int
meet(T?, T) = T
meet(any, T) = T
meet(T, never) = never
```

```vj
// Join used in ternary
let x = condition ? 42 : 3.14  // Type: float (join of int, float)

// Join used in array literals
let arr = [1, 2.0, 3]  // Type: [float]
```

### 13.9 Type Category Predicates

The type system provides predicates for type capabilities:

| Predicate | Types | Usage |
|-----------|-------|-------|
| `is_arithmetic` | `int`, `float` | `+`, `-`, `*`, `/` |
| `is_comparable` | `int`, `float`, `string` | `<`, `>`, `<=`, `>=` |
| `is_equatable` | primitives, `null`, arrays, structs | `==`, `!=` |
| `is_logical` | `bool` | `&&`, `||`, `!` |
| `is_indexable` | arrays, strings | `arr[i]` |
| `is_callable` | functions | `func()` |
| `is_iterable` | arrays, strings | `for x in arr` |
| `is_hashable` | `int`, `float`, `string`, `bool` | map keys |

// Explicit: string to int (needs parsing)
let z: int = parseInt("42")  // 42
```

---

## 14. Type Operators

### 14.1 Reserved Type-Query Spellings

`typeof` and `instanceof` are reserved expression keywords in the current VJ
contract. They are not executable operators, built-in functions, or type-guard
syntax. The parser rejects expression forms using them with a stable reserved
feature diagnostic. This section records future design space only; the examples
are intentionally not valid VJ programs.

### 14.2 Type Cast

```vj
// Type assertion
let value: any = getData()
let num = value as int

// Safe cast with null
let maybeNum = value as? int  // Returns int? (null if not int)
```

### 14.3 Type Guards (Future, Not Executable)

```text
Future syntax only; this is not accepted by the current parser.

func isString(value: any) -> value is string {
    return typeof value == "string"
}

func process(value: any) {
    if isString(value) {
        // value is narrowed to string here
        println(value.length)
    }
}
```

---

## 15. Future Extensions

### 15.1 Union Types

```text
Future syntax only; `instanceof` remains reserved and is not executable.

type StringOrNumber = string | int

func process(value: StringOrNumber) {
    if value instanceof string {
        println(value.toUpperCase())
    } else {
        println(value * 2)
    }
}
```

### 15.2 Intersection Types

```vj
type Named = { name: string }
type Aged = { age: int }
type Person = Named & Aged

let person: Person = { name: "Alice", age: 30 }
```

### 15.3 Literal Types

```vj
type Direction = "north" | "south" | "east" | "west"
type Digit = 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9

let dir: Direction = "north"  // OK
let d: Digit = 5              // OK
```

### 15.4 Conditional Types

```vj
type NonNullable<T> = T extends null ? never : T
type Unpacked<T> = T extends [infer U] ? U : T
```

---

## Appendix A: Type System Summary Table

| Feature | Syntax | Example |
|---------|--------|---------|
| Primitive | `int`, `float`, `string`, `bool` | `let x: int = 42` |
| Array | `[T]` | `let arr: [int] = [1,2,3]` |
| Dynamic object | `object` / `{key: value}` | `let value: object = { key: 1 }` |
| Tuple | `(T1, T2)` | `let t: (int, string)` |
| Nullable | `T?` | `let x: int? = null` |
| Function | `func(T) -> R` | `type F = func(int) -> int` |
| Generic | `Name<T>` | `struct Box<T> {}` |
| Constraint | `T: Interface` | `func f<T: Eq>(x: T)` |
| Alias | `type Name = T` | `type ID = int` |

Map and set type rows are intentionally absent: no public VJ map/set literal
or annotation contract exists yet.

### Deferred language surfaces (honesty lock)

These are **not** current product syntax. Docs, website copy, and
`vscode-vj` must not teach them as shipped:

| Surface | Current product substitute |
| --- | --- |
| `{K:V}` / `Map` / `Set` annotations | `object` open bags; typed structs |
| Language `Result<T,E>` / `Ok` / `Err` | `throw`/`catch` or a module-local enum |
| `async` / `await` / `Promise.all` | Synchronous APIs; concurrency roadmap only |
| Soft `unknown`/`object.field` → concrete `T` | Explicit `as T` (including `as func(...)`) |

---

## Appendix B: Quick Reference

```vj
// Primitive types
let i: int = 42
let f: float = 3.14
let s: string = "hello"
let b: bool = true

// Collections
let arr: [int] = [1, 2, 3]
let bag: object = {"a": 1}   // open bag; no `{string: int}` map annotation yet

// Nullable
let maybe: int? = null
let value = maybe ?? 0
let safe = maybe?.toString()

// Generics
struct Box<T> { value: T }
func id<T>(x: T) -> T { return x }

// Interfaces
interface Printable { func print() }
struct Doc: Printable { func print() {} }

// Type aliases
type UserId = int
type Handler = func(Event) -> void
```

---

## Appendix C: Implementation Architecture

### C.1 Type System Components

The type system is implemented across several modules in `src/semantic/`:

| File | Purpose |
|------|---------|
| `type.c/h` | Core type definitions, creation, utilities |
| `type_checker.c/h` | Expression type checking, error reporting |
| `type_infer.c/h` | Constraint-based type inference |
| `type_compat.c/h` | Type compatibility and coercion |
| `symbol_table.c/h` | Variable/function type bindings |

### C.2 Type Representation

Types are represented by the `Type` struct:

```c
struct Type {
    TypeKind kind;      // TYPE_INT, TYPE_FLOAT, TYPE_ARRAY, etc.
    uint32_t flags;     // TYPE_FLAG_NULLABLE, TYPE_FLAG_CONST, etc.
    uint32_t id;        // Unique type ID
    
    union {
        TypeArray array;        // For TYPE_ARRAY
        TypeFunction function;  // For TYPE_FUNCTION
        TypeStruct structure;   // For TYPE_STRUCT
        TypeVar var;            // For TYPE_VAR (inference)
    } as;
};
```

### C.3 Type Kinds

| Kind | Description | Data |
|------|-------------|------|
| `TYPE_VOID` | No value | - |
| `TYPE_NULL` | Null value | - |
| `TYPE_BOOL` | Boolean | - |
| `TYPE_INT` | 64-bit integer | - |
| `TYPE_FLOAT` | 64-bit float | - |
| `TYPE_STRING` | UTF-8 string | - |
| `TYPE_ARRAY` | Homogeneous array | element_type, size |
| `TYPE_FUNCTION` | Callable | params, return_type |
| `TYPE_STRUCT` | User-defined | name, fields |
| `TYPE_ANY` | Gradual top type | Tagged dynamic `VjValue` / `IR_TYPE_ANY` |
| `TYPE_OBJECT` | Open JSON-shaped object | Semantic-only; IR/runtime share `any` dynamic-tag ABI (VLDD-005) |
| `TYPE_NEVER` | Bottom type | - |
| `TYPE_VAR` | Type variable | id, resolved |

### C.4 Type Inference

Type inference uses a Hindley-Milner inspired constraint-based approach:

1. **Generate Constraints**: Traverse AST, create type variables for unknowns
2. **Collect Constraints**: Record relationships (equality, compatibility)
3. **Solve Constraints**: Use unification to find substitutions
4. **Apply Substitution**: Replace type variables with concrete types

```c
// Constraint kinds
CONSTRAINT_EQUAL,       // T1 = T2
CONSTRAINT_COMPATIBLE,  // T1 can be assigned T2
CONSTRAINT_ARITHMETIC,  // T supports +, -, *, /
CONSTRAINT_CALLABLE,    // T is a function type
CONSTRAINT_INDEXABLE,   // T supports [i] access
```

### C.5 Compatibility Checking Flow

```
type_compat_check(target, source)
    │
    ├─> Resolve type variables
    ├─> Check for error/unknown types
    ├─> Check exact equality
    ├─> Check subtype relationship
    ├─> Check for coercion
    └─> Return CompatResult
```

### C.6 Memory Management

Types are allocated in arenas for efficient memory management:

- **TypeContext**: Manages all types, caches primitives
- **Arena allocation**: Types live for the compilation unit
- **No reference counting**: Types are immutable after creation

---

## Changelog

- **v1.1** (2026-01-12): Type compatibility implementation
  - Detailed compatibility levels and coercion rules
  - Subtyping with variance for functions/arrays
  - Join/meet operations for type lattice
  - Context-specific compatibility rules
  - Implementation architecture documentation
  
- **v1.0** (2026-01-09): Initial type system specification
  - Primitive types and their sizes
  - Composite types (arrays, maps, tuples)
  - Nullable types with `?` modifier
  - Generics with constraints
  - Structural typing rules
  - Future extensions roadmap
