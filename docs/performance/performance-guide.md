# VJ Language Performance Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> Best practices and techniques for writing high-performance VJ code

## Table of Contents

1. [Performance Overview](#performance-overview)
2. [Compiler Optimization Levels](#compiler-optimization-levels)
3. [Memory Management](#memory-management)
4. [Data Structures](#data-structures)
5. [Loops and Iteration](#loops-and-iteration)
6. [Functions and Inlining](#functions-and-inlining)
7. [Concurrency Performance](#concurrency-performance)
8. [String Optimization](#string-optimization)
9. [Numeric Computation](#numeric-computation)
10. [Profiling and Benchmarking](#profiling-and-benchmarking)
11. [Common Pitfalls](#common-pitfalls)
12. [Performance Checklist](#performance-checklist)

---

## Performance Overview

VJ Language is designed for high performance through:

- **Ahead-of-Time (AOT) compilation** with aggressive optimizations
- **Efficient garbage collection** with generational collection
- **Native code generation** for maximum performance

### Performance Tiers

| Tier | Description | Use Case |
|------|-------------|----------|
| Interpreted | Fast startup, debug mode | Development |
| Native AOT | Pre-compiled, maximum speed | Production |

---

## Compiler Optimization Levels

### Optimization Flags

```bash
# No optimization (fastest compile, slowest run)
vj build -O0 main.vj

# Basic optimization (balanced)
vj build -O1 main.vj

# Standard optimization (recommended for production)
vj build -O2 main.vj

# Aggressive optimization (maximum performance)
vj build -O3 main.vj

# Size optimization (smaller binary)
vj build -Os main.vj
```

### What Each Level Does

| Level | Optimizations Applied |
|-------|----------------------|
| `-O0` | None (debug mode) |
| `-O1` | Constant folding, dead code elimination, bytecode peephole cleanup |
| `-O2` | + Constant propagation, CSE, copy propagation, algebraic simplification, strength reduction |
| `-O3` | + Tail-call, loop-invariant, loop-unroll, and escape-analysis scheduling |
| `-Os` | Size-focused: `-O2` without size-increasing transforms |

### Link-Time Optimization (LTO)

Enable LTO for cross-module optimization:

```bash
vj build -O3 --lto main.vj
```

LTO benefits:
- Cross-module inlining
- Better dead code elimination
- Improved devirtualization

---

## Memory Management

### Arena Allocation

For short-lived allocations, use arena patterns:

```vj
// ❌ Many small allocations (slower)
func processItems(items: [Item]) -> [Result] {
    mut results: [Result] = []
    for item in items {
        results.push(processItem(item))  // Each push may allocate
    }
    return results
}

// ✅ Pre-allocate when size is known
func processItems(items: [Item]) -> [Result] {
    mut results = Array<Result>(items.length)  // Pre-allocate
    for item in items {
        results.push(processItem(item))
    }
    return results
}
```

### Avoid Allocation in Hot Loops

```vj
// ❌ Creates new string each iteration
for i = 0; i < 1000000; i++ {
    let msg = "Processing item ${i}"  // String allocation
    log(msg)
}

// ✅ Reuse buffers when possible
mut buffer = StringBuilder()
for i = 0; i < 1000000; i++ {
    buffer.clear()
    buffer.append("Processing item ").appendInt(i)
    log(buffer.toString())
}
```

### Object Pooling

For frequently created/destroyed objects:

```vj
struct ObjectPool<T> {
    pool: [T]
    factory: () -> T
    
    func acquire(this) -> T {
        if this.pool.length > 0 {
            return this.pool.pop()
        }
        return this.factory()
    }
    
    func release(this, obj: T) {
        this.pool.push(obj)
    }
}

// Usage
let pool = ObjectPool<Connection> {
    pool: [],
    factory: () => Connection.new()
}

let conn = pool.acquire()
// ... use connection ...
pool.release(conn)
```

### Minimize GC Pressure

```vj,pseudocode
// ❌ Creates intermediate arrays
let result = items
    .filter((x) => x > 0)      // New array
    .map((x) => x * 2)         // New array
    .filter((x) => x < 100)    // New array

// ✅ Use lazy evaluation / streaming
let result = items
    .lazy()
    .filter((x) => x > 0)
    .map((x) => x * 2)
    .filter((x) => x < 100)
    .collect()
```

The `filter`/`map`/`lazy` chain above is illustrative pseudocode for a future
higher-order collection API, not executable VJ syntax. Use an explicit loop
with `array.push` for the current language surface.

---

## Data Structures

### Choose the Right Structure

| Operation | Array | Map | Set |
|-----------|-------|-----|-----|
| Index access | O(1) | - | - |
| Key lookup | O(n) | O(1)* | O(1)* |
| Insert end | O(1)* | O(1)* | O(1)* |
| Insert middle | O(n) | O(1)* | O(1)* |
| Delete | O(n) | O(1)* | O(1)* |
| Iteration | O(n) | O(n) | O(n) |

\* Amortized

### Array vs Map for Lookup

```vj
// ❌ Linear search - O(n)
func findUser(users: [User], id: int) -> User? {
    for user in users {
        if user.id == id {
            return user
        }
    }
    return null
}

// ✅ Map lookup - O(1)
func findUser(users: Map<int, User>, id: int) -> User? {
    return users.get(id)
}
```

### Struct Layout

Arrange fields for cache efficiency:

```vj
// ❌ Unoptimized layout (may have padding)
struct BadLayout {
    a: bool      // 1 byte + 7 padding
    b: float     // 8 bytes
    c: bool      // 1 byte + 7 padding
    d: float     // 8 bytes
}  // Total: 32 bytes

// ✅ Optimized layout
struct GoodLayout {
    b: float     // 8 bytes
    d: float     // 8 bytes
    a: bool      // 1 byte
    c: bool      // 1 byte + 6 padding
}  // Total: 24 bytes
```

### Use Typed Arrays for Numeric Data

```vj
// ❌ Generic array (boxed values)
let numbers: [any] = [1, 2, 3, 4, 5]

// ✅ Typed array (unboxed, cache-friendly)
let numbers: [int] = [1, 2, 3, 4, 5]
```

---

## Loops and Iteration

### Loop Unrolling

The compiler automatically unrolls small loops, but you can help:

```vj
// Let the compiler decide (usually best)
for i = 0; i < n; i++ {
    process(data[i])
}

// Manual unrolling for very hot loops
for i = 0; i < n; i += 4 {
    process(data[i])
    process(data[i + 1])
    process(data[i + 2])
    process(data[i + 3])
}
// Handle remainder
for i = n - (n % 4); i < n; i++ {
    process(data[i])
}
```

### Loop Invariant Hoisting

```vj
// ❌ Repeated computation inside loop
for i = 0; i < items.length; i++ {
    let factor = config.scale * 2.0  // Computed each iteration
    items[i] *= factor
}

// ✅ Hoist invariants outside
let factor = config.scale * 2.0  // Computed once
for i = 0; i < items.length; i++ {
    items[i] *= factor
}
```

### Avoid Function Calls in Loop Conditions

```vj
// ❌ Function called each iteration
for i = 0; i < items.count(); i++ {
    // ...
}

// ✅ Cache the value
let count = items.count()
for i = 0; i < count; i++ {
    // ...
}
```

### Use Appropriate Loop Style

```vj
// For simple iteration, classic for is often fastest
for i = 0; i < n; i++ {
    arr[i] = i * 2
}

// Functional style is planned; use an explicit loop today.
import array from "std/array"
mut result: [Result] = []
for item in items {
    result = array.push(result, transform(item))
}
```

---

## Functions and Inlining

### Keep Hot Functions Small

```vj
func square(x: int) -> int {
    return x * x
}

// Small leaf functions are candidates for compiler-managed inlining.
func min(a: int, b: int) -> int {
    return a < b ? a : b
}
```

### Avoid Virtual Dispatch in Hot Paths

```vj
// ❌ Dynamic dispatch (slower)
func processShape(shape: Shape) {
    shape.draw()  // Virtual call
}

// ✅ Monomorphize for known types
func processCircle(circle: Circle) {
    circle.draw()  // Direct call
}
```

### Use Compile-Time Computation

```vj
// ❌ Runtime computation
func getSineTable() -> [float] {
    mut table: [float] = []
    for i = 0; i < 360; i++ {
        table.push(sin(i * PI / 180))
    }
    return table
}

// ✅ Compile-time computation
const SINE_TABLE = comptime {
    mut table: [float] = []
    for i = 0; i < 360; i++ {
        table.push(sin(i * PI / 180))
    }
    table
}
```

### Tail Call Optimization

```vj
// ❌ Not tail-recursive (builds stack)
func factorial(n: int) -> int {
    if n <= 1 { return 1 }
    return n * factorial(n - 1)
}

// ✅ Tail-recursive (constant stack)
func factorial(n: int, acc: int = 1) -> int {
    if n <= 1 { return acc }
    return factorial(n - 1, n * acc)  // Tail call
}
```

---

## Concurrency Performance

### Choose Appropriate Granularity

```vj
// ❌ Too fine-grained (overhead dominates)
for item in items {
    async {
        process(item)  // Tiny task
    }
}

// ✅ Appropriate granularity
let chunks = items.chunk(1000)
for chunk in chunks {
    async {
        for item in chunk {
            process(item)
        }
    }
}
```

### Use Parallel Collections

```vj,pseudocode
// ❌ Sequential processing
let results = items.map((x) => expensiveOperation(x))

// ✅ Parallel processing (for CPU-bound work)
let results = items
    .parallel()
    .map((x) => expensiveOperation(x))
    .collect()
```

The `parallel` collection chain is illustrative pseudocode. The current VJ
contract does not expose `.parallel()` or collection `.map()` methods.

### Avoid Lock Contention

```vj,pseudocode
// ❌ High contention
mut counter = Atomic<int>(0)
for i = 0; i < 1000000; i++ {
    async {
        counter.increment()  // All threads contend
    }
}

// ✅ Reduce contention with local counters
let localCounters: [Atomic<int>] = Array(numThreads).map(() => Atomic<int>(0))
// Each thread uses its own counter, sum at end
```

The collection construction in this example is illustrative pseudocode; VJ
does not currently expose `Array(...).map()`.

### Use Lock-Free Data Structures

```vj
import { MPMCQueue } from "std.concurrent"

// Lock-free queue for producer-consumer
let queue = MPMCQueue<Task>()

// Producers
async {
    queue.push(task)  // Lock-free
}

// Consumers
async {
    let task = queue.pop()  // Lock-free
}
```

---

## String Optimization

### Avoid String Concatenation in Loops

```vj
// ❌ O(n²) - creates new string each iteration
mut result = ""
for item in items {
    result = result + item.toString()
}

// ✅ O(n) - use StringBuilder
mut builder = StringBuilder()
for item in items {
    builder.append(item.toString())
}
let result = builder.toString()
```

### Pre-compute String Lengths

```vj
// ❌ Multiple length calculations
if str.length > 10 && str.length < 100 {
    println("Length is ${str.length}")
}

// ✅ Cache the length
let len = str.length
if len > 10 && len < 100 {
    println("Length is ${len}")
}
```

### Use String Interning

```vj
// For frequently used strings
const STATUS_OK = "OK"
const STATUS_ERROR = "ERROR"

func getStatus(code: int) -> string {
    // Returns interned string (no allocation)
    return code == 200 ? STATUS_OK : STATUS_ERROR
}
```

---

## Numeric Computation

### Use Appropriate Types

```vj
// ❌ Unnecessary precision
let index: float = 0.0
for i = 0; i < 1000; i++ {
    index += 1.0
}

// ✅ Use integers for integer operations
mut index: int = 0
for i = 0; i < 1000; i++ {
    index += 1
}
```

### Avoid Unnecessary Conversions

```vj
// ❌ Implicit conversions
let x: float = 1 + 2  // int -> float conversion

// ✅ Use consistent types
let x: float = 1.0 + 2.0  // No conversion
```

### Use SIMD When Available

```vj
import { simd } from "std.simd"

// ❌ Scalar operations
for i = 0; i < n; i++ {
    result[i] = a[i] + b[i]
}

// ✅ SIMD operations (4x or 8x throughput)
simd.addArrays(result, a, b)
```

### Prefer Multiplication Over Division

```vj
// ❌ Division is slow
for i = 0; i < n; i++ {
    result[i] = values[i] / 2.0
}

// ✅ Multiplication is faster
for i = 0; i < n; i++ {
    result[i] = values[i] * 0.5
}
```

---

## Profiling and Benchmarking

### Built-in Profiler

```bash
# Run with profiler
vj run --profile main.vj

# Generate flamegraph
vj run --profile --flamegraph main.vj
```

### Code Profiling API

```vj
import { profile, Profiler } from "std.profile"

// Simple function timing
@profile
func expensiveOperation() {
    // ...
}

// Manual profiling
func customProfiling() {
    let profiler = Profiler.start("my_operation")
    // ... operation ...
    profiler.stop()
    println("Elapsed: ${profiler.elapsedMs()}ms")
}
```

### Benchmarking

```text
VJ does not currently ship a std.testing benchmark API. Use the repository\x27s native benchmark harnesses or an external timing harness for performance measurements.
```

### Memory Profiling

```bash
# Run with memory profiler
vj run --memory-profile main.vj

# Analyze heap snapshots
vj analyze-heap heap.snapshot
```

---

## Common Pitfalls

### 1. Excessive Object Creation

```vj
// ❌ Creates new Point each call
func movePoint(p: Point, dx: float, dy: float) -> Point {
    return Point { x: p.x + dx, y: p.y + dy }
}

// ✅ Modify in place when possible
func movePoint(p: Point, dx: float, dy: float) {
    p.x += dx
    p.y += dy
}
```

### 2. Using Closures Unnecessarily

```vj,pseudocode
// ❌ Closure allocates environment
let results = items.map((x) => {
    let factor = 2  // Captured in closure
    return x * factor
})

// ✅ Inline the value
let results = items.map((x) => x * 2)
```

These higher-order collection calls are illustrative only; use an explicit
indexed loop and `array.push` with the current VJ API.

### 3. Not Using Early Exit

```vj
// ❌ Processes all items even if found early
func contains(items: [Item], target: int) -> bool {
    mut found = false
    for item in items {
        if item.id == target {
            found = true
        }
    }
    return found
}

// ✅ Exit early
func contains(items: [Item], target: int) -> bool {
    for item in items {
        if item.id == target {
            return true
        }
    }
    return false
}
```

### 4. Unnecessary Bounds Checking

```vj
// ✅ Use an explicit accumulator
mut result = 0
for value in arr {
    result = result + value
}
```

---

## Performance Checklist

Use this checklist for performance-critical code:

### Compilation
- [ ] Using appropriate optimization level (`-O2` or `-O3`)
- [ ] LTO enabled for production builds
- [ ] Profile-guided optimization (PGO) for critical paths

### Memory
- [ ] Pre-allocating collections when size is known
- [ ] Avoiding allocation in hot loops
- [ ] Using object pooling for frequently created objects
- [ ] Minimizing GC pressure with lazy evaluation

### Data Structures
- [ ] Using appropriate data structure for operations
- [ ] Optimized struct field layout
- [ ] Using typed arrays for numeric data

### Loops
- [ ] Loop invariants hoisted
- [ ] Early exits for search operations
- [ ] Appropriate granularity for parallel loops

### Functions
- [ ] Hot functions marked for inlining
- [ ] Tail recursion used where applicable
- [ ] Compile-time computation for constants

### Concurrency
- [ ] Appropriate task granularity
- [ ] Minimal lock contention
- [ ] Lock-free data structures where beneficial

### Strings
- [ ] StringBuilder for concatenation
- [ ] String interning for frequent strings
- [ ] Cached string lengths

### Profiling
- [ ] Profiled before optimizing
- [ ] Benchmarked critical paths
- [ ] Memory usage analyzed

---

## Additional Resources

- [Benchmarks Documentation](BENCHMARKS.md)
- [Profiling Guide](../guides/profiling-guide.md)
- [Native Compilation](../reference/backend-api.md)

---

*Last updated: January 2026*
*VJ Language Version: 1.0.0*
