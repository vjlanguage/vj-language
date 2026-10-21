# VJ Language FAQ

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> Frequently Asked Questions about VJ Language

## Table of Contents

1. [General Questions](#general-questions)
2. [Language Design](#language-design)
3. [Syntax Questions](#syntax-questions)
4. [Types and Type System](#types-and-type-system)
5. [Memory Management](#memory-management)
6. [Performance](#performance)
7. [Tooling](#tooling)
8. [Comparison with Other Languages](#comparison-with-other-languages)
9. [Learning and Resources](#learning-and-resources)
10. [Contributing](#contributing)

---

## General Questions

**Truth-Source Status**: Current explainer/reference only. Treat [docs/project/RELEASE.md#current-public-release-state](../project/RELEASE.md#current-public-release-state) and [docs/project/RELEASE.md#current-public-maturity-model](../project/RELEASE.md#current-public-maturity-model) as the canonical owners for Stage 9 release status and maturity wording.

### What is VJ Language?

VJ (pronounced "vee-jay") is a systems-oriented programming language designed for game development, web development, and typed application/runtime workflows. It combines:

- Simple, readable syntax similar to modern languages
- Strong static typing with type inference
- LLVM-backed native compilation and a stack-based bytecode VM
- Memory safety with garbage collection
- Cross-platform support (Linux, macOS, Windows)

---

### Why create another programming language?

VJ was created to fill a gap between:
- **High-level languages** (Python, JavaScript) that are easy to use but often trade away static guarantees and ahead-of-time control
- **Low-level languages** (C, Rust) that expose more runtime/control detail but carry a steeper implementation burden

VJ aims to combine scripting-language ergonomics with a compiled language toolchain, typed runtime contracts, and explicit ownership boundaries.

---

### What is VJ best suited for?

VJ is currently aimed at:
- **Game development** - Iterative scripting with typed runtime support
- **Web services and tooling** - Async/await, HTTP primitives, and module-based composition
- **CLI tools** - Native build/run workflows and shipped toolchain coverage
- **Data processing** - Strong typing, pattern matching, and stdlib support
- **General scripting** - Simple syntax and cross-platform builds

---

### What platforms does VJ support?

For shipped GA `release-*` artifacts, the canonical public support list lives in the [Supported GA Platform Matrix](../project/RELEASE.md#supported-ga-platform-matrix).

Current implementation/platform coverage includes:
- **Linux** (x86_64, ARM64)
- **macOS** (x86_64, ARM64/Apple Silicon)
- **Windows** (x86_64, buildable implementation coverage only; not in the current published-release scope)
- **WebAssembly** (browser and WASI)

Buildable non-matrix targets such as WebAssembly (browser/WASI) can still appear in docs as implementation/runtime coverage, but they are not GA-supported `release-*` artifacts unless they are promoted into the matrix above.

For shipped GA `release-*` artifacts, the canonical public support list lives in the [Supported GA Platform Matrix](../project/RELEASE.md#supported-ga-platform-matrix).
Current implementation/platform coverage includes:
Buildable non-matrix targets such as WebAssembly (browser/WASI) can still appear in docs as implementation/runtime coverage, but they are not GA-supported `release-*` artifacts unless they are promoted into the matrix above.

---

### Is VJ production-ready?

VJ is not yet public GA; the active public line is the Stage 9 prerelease `v1.0.0-beta.1` on the Alpha / early Beta track.

VJ is not yet public GA. Stage 9 productization and release work is still in progress, so treat the current line as Alpha / early Beta rather than a finished production release.

Stages 1-8 describe implementation breadth and historical completion, not public release certification.

Stage 9 is the active release-readiness and GA-closing stage for the current public line. It is not the sole project direction: portable language delivery, grammar-contract closure, and the separate workflow-platform plans are ordered by the [current product direction](../plan/vj-product-direction-2026-07-18.md).

Stage 9 release-train naming follows `Alpha -> Beta -> RC -> GA`. Treat [docs/project/RELEASE.md#canonical-release-train-order](../project/RELEASE.md#canonical-release-train-order) as the canonical owner for promotion order and train naming.

Treat [docs/project/RELEASE.md#current-public-maturity-model](../project/RELEASE.md#current-public-maturity-model) as the canonical owner for public maturity-model wording.

Treat [docs/project/RELEASE.md#current-public-release-state](../project/RELEASE.md#current-public-release-state) as the canonical owner for release status, version identity, supported platforms, and prerelease/GA wording.

The current prerelease identity is `v1.0.0-beta.1`. Treat [docs/project/RELEASE.md#release-identity-consistency](../project/RELEASE.md#release-identity-consistency) as the canonical owner for release status, version identity, supported platforms, and prerelease/GA wording.

It is suitable for:
- Personal projects ✅
- Prototypes ✅
- Small internal tools ✅
- Controlled evaluation of performance-critical workflows ✅

Large production deployments should wait for the Stage 9 GA release evidence and then evaluate the exact support tier and readiness claims against the release docs.

---

### What is VJ's license?

VJ Language is released under the **Apache License 2.0**, which allows:
- Commercial use
- Modification
- Distribution
- Private use

---

## Language Design

### Why does VJ use `func` instead of `function` or `def`?

`func` was chosen for:
- **Brevity** - Shorter than `function`
- **Clarity** - More explicit than `fn`
- **Familiarity** - Used by Go, Swift, and others

---

### Why are variables immutable by default?

Immutability by default:
- **Prevents bugs** - Accidental mutation is a common source of errors
- **Enables optimization** - Compiler can reason about values
- **Improves readability** - You know a value won't change
- **Thread safety** - Immutable values are safe to share

Use `mut` when you need mutability:
```vj
let x = 42        // Immutable
mut counter = 0   // Mutable
```

---

### Why no classes? Why structs?

VJ uses structs instead of classes because:
- **Simplicity** - No inheritance hierarchy complexity
- **Composition over inheritance** - Encourages better design
- **Value semantics** - More predictable behavior
- **Performance** - No vtable overhead by default

You can achieve polymorphism through:
- Interfaces (planned)
- Generics
- Pattern matching

---

### Does VJ have null safety?

Yes! VJ has nullable types:

```vj
let name: string = "Alice"     // Cannot be null
let nickname: string? = null   // Can be null

// Must check before using
if nickname != null {
    println(nickname)
}

// Or use safe operators
println(nickname ?? "No nickname")
```

---

### Does VJ support operator overloading?

Yes, VJ supports operator overloading for structs:

```vj
struct Vector2 {
    x: float
    y: float
    
    operator +(this, other: Vector2) -> Vector2 {
        return Vector2 { x: this.x + other.x, y: this.y + other.y }
    }
}

let a = Vector2 { x: 1, y: 2 }
let b = Vector2 { x: 3, y: 4 }
let c = a + b  // Uses overloaded operator
```

---

## Syntax Questions

### Are semicolons required?

Semicolons are **optional** in VJ. The parser automatically inserts them based on context:

```vj
// Both are valid
let x = 42
let y = 43;
```

However, you may need semicolons in specific cases:
```vj
// Multiple statements on one line
let a = 1; let b = 2
```

---

### How do I write multi-line strings?

Use triple quotes:

```vj
let text = """
    This is a multi-line string.
    It preserves formatting and
    can span multiple lines.
"""
```

---

### How do I do string interpolation?

Use `${}` inside strings:

```vj
let name = "Alice"
let age = 25
println("${name} is ${age} years old")
println("2 + 2 = ${2 + 2}")
```

---

### How do I write comments?

VJ supports three types of comments:

```vj
// Single-line comment

/*
   Multi-line
   comment
*/

/// Documentation comment
/// @param name The person's name
func greet(name: string) {
    println("Hello, ${name}")
}
```

---

### What's the difference between `let` and `const`?

- `let` - Declares a variable (immutable by default)
- `const` - Declares a compile-time constant

```vj
let x = computeValue()   // Evaluated at runtime
const PI = 3.14159       // Evaluated at compile time
```

`const` must be initialized with a value known at compile time.

---

## Types and Type System

### Does VJ have type inference?

Yes! VJ can infer types in most cases:

```vj
let x = 42          // Inferred as int
let y = 3.14        // Inferred as float
let name = "Alice"  // Inferred as string
let numbers = [1, 2, 3]  // Inferred as [int]
```

Type annotations are optional but can help with clarity:
```vj
let x: int = 42
```

---

### How do generics work?

VJ supports generic functions and structs:

```vj
// Generic function
func identity<T>(value: T) -> T {
    return value
}

// Generic struct
struct Box<T> {
    value: T
}

// Usage
let x = identity<int>(42)
let y = identity("hello")  // Type inferred
let box = Box<string> { value: "content" }
```

---

### What is a union type?

Union types allow a value to be one of several types:

```vj
let result: int | string = computeResult()
```

Narrow with runtime-checked `as T` (or keep the value typed). Do not use
reserved `typeof` / `instanceof` — they are rejected, not product APIs
(`docs/plan/vj-language-operator-capability-matrix.md`).

---

### How do I check types at runtime?

Do not use `typeof` — it is reserved and rejected by the parser. Narrow with
runtime-checked `as T` (throws on mismatch):

```vj
let value: any = getData()
let text: string = value as string
println(text)
```

See `docs/design/types.md` (VLDD-001/002).

---

## Memory Management

### Does VJ have garbage collection?

Yes, VJ uses automatic garbage collection. You don't need to manually free memory:

```vj
func createData() -> Data {
    let data = Data { ... }  // Allocated
    return data
}

// When data is no longer referenced, it's automatically collected
```

---

### Can I control memory allocation?

For performance-critical code, you can:

1. **Use arenas** for bulk allocation/deallocation
2. **Pre-allocate collections** when size is known
3. **Use object pooling** for frequently created objects

```vj
// Pre-allocate
let arr = Array<int>(1000)  // Reserve space for 1000 elements

// Object pooling
let pool = ObjectPool<Connection>(10)
let conn = pool.acquire()
// ... use connection ...
pool.release(conn)
```

---

### Is VJ memory-safe?

Yes, VJ prevents common memory errors:

- **No null pointer dereferences** - Nullable types must be checked
- **No buffer overflows** - Array bounds are checked
- **No use-after-free** - Garbage collection handles memory
- **No data races** - Synchronization primitives provided

---

## Performance

### How fast is VJ?

Stage 9 keeps public performance claims intentionally narrow:
- **`zig build bench-runtime`** is the owned runtime throughput/startup lane
- **`zig build bench-memory`** is the owned allocator and memory/RSS lane
- **Explicitly named stdlib-heavy benchmark commands** are public only when the claim stays scoped to that exact command

Do not treat generic language-comparison claims as release-ready proof yet. Exact performance depends on the specific use case and the named benchmark lane behind the claim. See [docs/project/RELEASE.md#public-runtime-and-stdlib-performance-claims](../project/RELEASE.md#public-runtime-and-stdlib-performance-claims).

---

### How do I optimize VJ code?

1. **Use release builds:** `zig build -Doptimize=ReleaseFast`
2. **Profile first:** Don't optimize without data
3. **Reduce allocations:** Reuse objects, use pre-allocation
4. **Use appropriate data structures:** Maps for lookup, arrays for iteration
5. **Enable LTO:** `zig build --lto`

See [Performance Guide](../performance/performance-guide.md) for detailed tips.

---

### Does VJ support SIMD?

Yes, through the `std.simd` module:

```vj
import { simd } from "std.simd"

// Vectorized operations
simd.addArrays(result, a, b)
```

---

## Tooling

### What IDE support is available?

- **VS Code** - Full extension with syntax highlighting, IntelliSense, debugging
- **Vim/Neovim** - Syntax highlighting, LSP support
- **Emacs** - Major mode available
- **Sublime Text** - Syntax package

---

### Is there a package manager?

Yes, VJ has `vjpm`, but at Stage 9 it is still a Beta/manual source/dev-install-only auxiliary
tool rather than the public release installer. Supported public onboarding remains the unpacked
release bundle `bin/vj` path described in
[`docs/project/RELEASE.md`](../project/RELEASE.md#package-manager-install-mode-decision).
Final Stage 9 GA decision: public onboarding still stays on that release bundle path for first
GA, while any shipped package-distribution lane would be a separately owned follow-on surface
rather than the default install story.
Its shipped package-source contract is still limited to already staged `vj_packages/<name>/`
content or `VJPM_REGISTRY=file://...` for focused validation; authenticated remote/private
registry flows remain future work.

```bash
# Initialize a new project manifest
vjpm init -y

# Add a dependency from an already available staged or file-backed source
vjpm add demo-pkg@1.2.3

# Install from the same shipped Stage 9 source contract
VJPM_REGISTRY=file:///absolute/path/to/vj-registry vjpm install

# Or install only when dependencies are already staged under vj_packages/<name>/
vjpm install
```

---

### How do I debug VJ code?

1. **Print debugging:**
   ```vj
   println("x = ${x}")
   ```

2. **Built-in debugger:**
   ```bash
   vj debug program.vj
   ```

3. **VS Code debugger:**
   - Set breakpoints in editor
   - Press F5 to start debugging

---

### How do I format code?

```bash
# Format a file
vj format file.vj

# Format all files
vj format .

# Check formatting (CI)
vj format --check .
```

---

## Comparison with Other Languages

These comparisons describe runtime shape, language ergonomics, and tooling boundaries only.
Treat [../project/RELEASE.md#public-nodego-class-competitiveness-claim-boundary](../project/RELEASE.md#public-nodego-class-competitiveness-claim-boundary) as the canonical owner for any public Node/Go-class competitiveness wording or broad performance-positioning claims.

### How is VJ different from TypeScript?

| Feature | VJ | TypeScript |
|---------|-----|------------|
| Runtime | Compiled native | Node.js/Browser |
| Type checking | Compile-time | Compile-time |
| Performance claims | See owned benchmark lanes in `docs/project/RELEASE.md` | Depends on engine/runtime/workload |
| Memory | Garbage collected | Garbage collected |
| Concurrency | Built-in async/channels | Promises/async |

---

### How is VJ different from Go?

| Feature | VJ | Go |
|---------|-----|-----|
| Generics | Yes | Yes (1.18+) |
| Error handling | Exceptions | Error returns |
| OOP | Structs with methods | Structs with methods |
| Syntax | C-like with modern features | C-like |
| Dependencies | Package manager | Go modules |

---

### How is VJ different from Rust?

| Feature | VJ | Rust |
|---------|-----|------|
| Memory safety | Garbage collection | Ownership/borrowing |
| Learning curve | Easier | Steeper |
| Compile/build claims | See owned benchmark lanes in `docs/project/RELEASE.md` | Depends on toolchain/workload |
| Performance claims | See owned benchmark lanes in `docs/project/RELEASE.md` | Depends on workload and release profile |
| Use case | General purpose | Systems programming |

---

### How is VJ different from Python?

| Feature | VJ | Python |
|---------|-----|--------|
| Typing | Static (required) | Dynamic (optional hints) |
| Performance claims | See owned benchmark lanes in `docs/project/RELEASE.md` | Depends on interpreter/runtime/workload |
| Syntax | C-like | Indentation-based |
| Concurrency | Native async/threads | GIL limitations |

---

## Learning and Resources

### Where can I learn VJ?

1. **Official Documentation:**
   - [Language Reference](../reference/language-reference.md)
   - [Tutorials](TUTORIALS.md)
   - [API Reference](../reference/api-reference.md)

2. **Examples:**
   - [Example Programs](../../examples/)

3. **Community:**
   - Discord server
   - GitHub discussions
   - Stack Overflow (tag: `vjlang`)

---

### Are there any books about VJ?

Currently, VJ documentation is the primary learning resource. Community books and courses may become available as the language grows.

---

### Can I use VJ for learning programming?

Yes! VJ is designed to be beginner-friendly while teaching good practices:
- Simple, readable syntax
- Helpful error messages
- Static typing catches errors early
- Modern features teach current best practices

---

## Contributing

### How can I contribute to VJ?

See [CONTRIBUTING.md](../CONTRIBUTING.md) for details. Ways to contribute:
- Report bugs
- Suggest features
- Improve documentation
- Submit code changes
- Help answer community questions

---

### Where do I report bugs?

Report bugs on [GitHub Issues](https://github.com/vjlang/vjlanguage/issues) with:
- VJ and Zig versions
- Operating system
- Steps to reproduce
- Expected vs actual behavior
- Minimal code example

---

### How are feature requests handled?

Feature requests go through:
1. **Discussion** on GitHub or Discord
2. **RFC proposal** for major features
3. **Community feedback**
4. **Implementation** if approved

---

## More Questions?

If your question isn't answered here:
- Check [Troubleshooting Guide](TROUBLESHOOTING.md)
- Ask on [Discord](https://discord.gg/vjlang)
- Search/ask on [GitHub Discussions](https://github.com/vjlang/vjlanguage/discussions)
- File an issue for documentation improvements

---

*Last updated: July 2026*
*Current Release Identity: v1.0.0-beta.1 prerelease*
