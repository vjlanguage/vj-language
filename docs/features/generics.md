# Generics in VJ Language

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

VJ Language supports generics (parametric polymorphism) for writing type-safe, reusable code. This document covers the syntax, semantics, and usage patterns for generics.

## Table of Contents

1. [Basic Syntax](#basic-syntax)
2. [Generic Functions](#generic-functions)
3. [Generic Structs](#generic-structs)
4. [Type Inference](#type-inference)
5. [Default Type Parameters](#default-type-parameters)
6. [Generic Constraints](#generic-constraints)
7. [Applied Types](#applied-types)
8. [Monomorphization](#monomorphization)
9. [Limitations](#limitations)
10. [Examples](#examples)

---

## Basic Syntax

Type parameters are declared using angle brackets `<>` after the function or struct name:

```vj
// Generic function with one type parameter
func identity<T>(x: T) -> T {
    return x
}

// Generic function with multiple type parameters
func swap<A, B>(a: A, b: B) -> (B, A) {
    return (b, a)
}

// Generic struct
struct Box<T> {
    value: T
}
```

### Type Parameter Names

Type parameter names follow identifier rules:
- Start with uppercase letter (convention: `T`, `U`, `V`, etc.)
- Can include letters and numbers
- Descriptive names encouraged: `Element`, `Key`, `Value`

---

## Generic Functions

### Declaration

```vj
func name<TypeParams>(params) -> ReturnType {
    // body
}
```

### Examples

```vj
// Single type parameter
func first<T>(arr: [T]) -> T {
    return arr[0]
}

// Multiple type parameters  
func map<T, U>(arr: [T], f: func(T) -> U) -> [U] {
    var result: [U] = []
    for item in arr {
        result = arrays.push(result, f(item))
    }
    return result
}

// Type parameter in return type only
func create<T>() -> T {
    return T()  // Requires default constructor
}
```

### Calling Generic Functions

```vj
// Explicit type arguments
let x = identity<int>(42)
let s = identity<string>("hello")

// Type inference (when possible)
let y = identity(42)      // T inferred as int
let z = identity("hello") // T inferred as string
```

---

## Generic Structs

### Declaration

```vj
struct Name<TypeParams> {
    field1: Type1
    field2: Type2
}
```

### Examples

```vj
// Single type parameter
struct Box<T> {
    value: T
}

// Multiple type parameters
struct Pair<A, B> {
    first: A
    second: B
}

// Nested generic types
struct Container<T> {
    items: [T]
    cache: Box<T>
}
```

### Using Generic Structs

```vj
// Explicit instantiation
let intBox: Box<int> = Box { value: 42 }
let pair: Pair<string, int> = Pair { first: "age", second: 25 }

// Type inference from initializer
let box = Box<float> { value: 3.14 }
```

---

## Type Inference

VJ can infer type arguments from:

1. **Function arguments**: The types of values passed to a function
2. **Variable declarations**: When the expected type is known
3. **Return context**: When the return type provides hints

```vj
// Inference from arguments
func first<T>(arr: [T]) -> T { ... }
let x = first([1, 2, 3])  // T = int, inferred from array element type

// Inference from context
let box: Box<string> = makeBox("hello")  // T = string from variable type
```

### When Inference Fails

Provide explicit type arguments when:
- No arguments to infer from
- Ambiguous situations
- Type parameter only appears in return type

```vj
// Must be explicit - no arguments to infer from
let empty = createEmpty<int>()

// Must be explicit - ambiguous conversion
let result = parse<float>("3.14")
```

---

## Default Type Parameters

Type parameters can have defaults:

```vj
func transform<T, R = T>(value: T) -> R {
    // R defaults to T if not specified
    return value as R
}

struct Result<T, E = Error> {
    value: T?
    error: E?
}
```

### Usage

```vj
// Using default
let r1: Result<int> = success(42)  // E defaults to Error

// Overriding default  
let r2: Result<int, CustomError> = fail(CustomError("oops"))
```

---

## Generic Constraints

Type parameters can be constrained to types that implement specific interfaces or traits. This ensures type safety while maintaining flexibility.

### Syntax

```vj
// Single constraint
struct SortedList<T: Comparable> {
    items: [T]
}

// Multiple constraints with +
struct HashMap<K: Hashable + Equatable, V> {
    // K must implement both Hashable and Equatable
    buckets: [Pair<K, V>]
}

// Constraints with default types
struct Cache<T: Hashable = int> {
    data: [T]
}
```

### Constraint Examples

```vj
// Function with single constraint
func find_max<T: Comparable>(a: T, b: T) -> T {
    return a > b ? a : b
}

// Function with multiple type parameters and constraints
func sort<T: Comparable>(arr: [T]) -> [T] {
    // Sort implementation
    return arr
}

// Multiple constraints
func index_of<T: Equatable + Hashable>(arr: [T], item: T) -> int? {
    // Uses both equality comparison and hashing
    return null
}
```

### Combining Constraints and Defaults

```vj
// Type parameter with both constraint and default
struct SortedCache<T: Comparable = int> {
    items: [T]
    max_size: int
}

// Multiple parameters with constraints and defaults
struct HashMap<K: Hashable + Equatable = int, V = string> {
    buckets: [Pair<K, V>]
    size: int
}
```

### Usage

```vj
// Instantiation with constraint satisfaction
let int_list: SortedList<int>;        // int is Comparable
let str_list: SortedList<string>;     // string is Comparable

let cache: Cache<int>;                 // Uses default int
let str_cache: Cache<string>;         // Overrides with string

// HashMap with defaults
let map1: HashMap;                     // K = int, V = string
let map2: HashMap<string, int>;       // K = string, V = int
```

### Implementation Status (100% complete - 2026-02-09)

✅ **Implemented:**
- Constraint syntax parsing (`T: Interface`)
- Multiple constraints (`T: A + B`)
- Constraints with defaults (`T: Comparable = int`)
- Type parameter instantiation in variable declarations
- Generic type resolution in semantic analysis
- IR generation for generic types
- Constraint validation at instantiation sites
- Built-in interface satisfaction for primitive types
- Type substitution and caching for instantiated types
- Custom struct interface tracking (`impl Interface for Type`)
- Method signature verification (dual-phase: Pass 1 + Pass 3)
- Missing method detection with clear diagnostics
- Parameter count and type validation

🔴 **Planned:**
- Generic methods on generic structs
- Variance annotations (covariance/contravariance)
- Higher-kinded types

---

## Applied Types

An "applied type" is a generic type with concrete type arguments:

```vj
// Applied types
Box<int>           // Box with int
Pair<string, int>  // Pair with string and int
Array<Box<float>>  // Nested applied types
```

### In Function Signatures

```vj
func process(box: Box<int>) -> Box<string> {
    return Box { value: toString(box.value) }
}

func compose<A, B, C>(
    f: func(A) -> B,
    g: func(B) -> C
) -> func(A) -> C {
    return func(x: A) -> C { return g(f(x)) }
}
```

---

## Monomorphization

VJ uses monomorphization (compile-time specialization) for generics:

1. **At compile time**, each unique type instantiation creates a specialized version
2. **No runtime overhead** - generics are as fast as hand-written code
3. **Code size tradeoff** - each instantiation adds to binary size

### Name Mangling

Specialized functions get mangled names:

```
identity<int>    -> identity_int
identity<float>  -> identity_float
Box<string>      -> Box_string
Pair<int, bool>  -> Pair_int_bool
```

### Deduplication

Identical instantiations are deduplicated:

```vj
identity<int>(1)   // Creates identity_int
identity<int>(2)   // Reuses existing identity_int
identity<int>(3)   // Reuses existing identity_int
```

---

## Limitations

### Current Limitations

1. **Generic constraints** (100% complete, 2026-02-09)
   - ✅ Constraint syntax supported: `T: Comparable`
   - ✅ Multiple constraints: `T: Hashable + Equatable`
   - ✅ Default type parameters with constraints: `T: Hashable = int`
   - ✅ Type parameter instantiation: `Box<int>`, `Pair<int, string>`
   - ✅ Built-in type constraints: int/float/string are Comparable, int/string are Hashable
   - ✅ Constraint validation at instantiation sites (rejecting invalid type arguments)
   - ✅ Custom struct interface tracking: `impl Comparable for Point { ... }`
   - ✅ Method signature verification: Validates required methods are implemented
   - 🟡 Generic methods on generic structs (planned)
   
   ```vj
   // SUPPORTED:
   struct SortedBox<T: Comparable> {
       value: T
   }
   
   func find_max<T: Comparable>(a: T, b: T) -> T {
       return a > b ? a : b
   }
   
   let box: Box<int>;  // Works - int is Comparable
   let pair: Pair<int, string>;  // Works
   let invalid: SortedBox<bool>;  // ERROR - bool is not Comparable
   ```

2. **Limited type inference**
   - May require explicit type arguments in complex cases

3. **No variadic type parameters**
   ```vj
   // NOT SUPPORTED:
   func tuple<T...>(args: T...) -> Tuple<T...>
   ```
   `T...` here illustrates a future variadic-generic design only. Current
   postfix `...` support applies to value parameters, not generic type packs.

4. **No higher-kinded types**
   ```vj
   // NOT SUPPORTED:
   func lift<F<_>, T>(value: T) -> F<T>
   ```

5. **No nested generic types**
   ```vj
   // NOT YET SUPPORTED:
   let nested: Box<Box<int>>;
   ```

### Parser Limitations

- Nested generic type expressions not yet supported (`Box<Box<int>>`)
- Some complex nested generic expressions may not parse correctly

---

## Examples

### Generic Container

```vj
struct Stack<T> {
    items: [T]
    
    func push(value: T) {
        items.push(value)
    }
    
    func pop() -> T? {
        return items.pop()
    }
    
    func isEmpty() -> bool {
        return items.length == 0
    }
}

// Usage
var intStack: Stack<int> = Stack { items: [] }
intStack.push(1)
intStack.push(2)
let top = intStack.pop()  // 2
```

### Generic Option Type

```vj
struct Option<T> {
    value: T?
    hasValue: bool
}

func some<T>(value: T) -> Option<T> {
    return Option { value: value, hasValue: true }
}

func none<T>() -> Option<T> {
    return Option { value: null, hasValue: false }
}

func map<T, U>(opt: Option<T>, f: func(T) -> U) -> Option<U> {
    if opt.hasValue {
        return some(f(opt.value))
    }
    return none<U>()
}
```

### Generic Result Type

```vj
struct Result<T, E = Error> {
    value: T?
    error: E?
    isOk: bool
}

func ok<T, E = Error>(value: T) -> Result<T, E> {
    return Result { value: value, error: null, isOk: true }
}

func err<T, E>(error: E) -> Result<T, E> {
    return Result { value: null, error: error, isOk: false }
}

func unwrapOr<T, E>(result: Result<T, E>, default: T) -> T {
    if result.isOk {
        return result.value
    }
    return default
}
```

---

## See Also

- [Type System](../guides/type-system.md)
- Language Syntax (unavailable retained target: `syntax.md`)
- [Standard Library](../reference/stdlib.md)
