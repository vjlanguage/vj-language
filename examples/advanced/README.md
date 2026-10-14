# VJ Language Advanced Examples

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

**Truth-Source Status**: Below-GA public advanced/reference lane.

These advanced examples remain public reference material and must not be treated as the default GA onboarding path for the current release line, even though their runnable files and local declarations are now camelCase-first.

For current GA onboarding, start with:

- `examples/tutorial/**` for the canonical language-learning path
- `examples/express/**` for the GA Express onboarding set
- `docs/project/RELEASE.md` for the release-owned public maturity and support contract

## Purpose
Advanced examples demonstrating sophisticated VJ language features that are still outside the first GA onboarding promise.

## Examples

| File | Topic | Description |
|------|-------|-------------|
| [01Generics.vj](01Generics.vj) | Generics | Type parameters and constraints |
| [02Concurrency.vj](02Concurrency.vj) | Concurrency | Async/await, channels, parallel processing |
| [03Traits.vj](03Traits.vj) | Traits | Interfaces and polymorphism |
| [04MemoryManagement.vj](04MemoryManagement.vj) | Memory | Ownership, borrowing, smart pointers |
| [05WebServer.vj](05WebServer.vj) | Web Development | HTTP server with routing and middleware |
| [06CliApp.vj](06CliApp.vj) | CLI Development | Command-line application with argument parsing |

## Prerequisites

Before diving into these advanced examples, make sure you understand:
- Basic VJ syntax (see basic examples (unavailable retained target: `../basic/`))
- Functions and closures
- Structs and enums
- Error handling with Result

## Running Examples

```bash
# Build and run a specific example
$VJ_ARTIFACT_ROOT/bin/vj run examples/advanced/01Generics.vj
```

## Topics Covered

### Generics
- Generic functions, structs, and enums
- Trait bounds and constraints
- Associated types

### Concurrency
- Async functions and await
- Spawning tasks
- Channels for communication
- Mutex and shared state

### Traits
- Trait definitions
- Implementing traits
- Trait objects for dynamic dispatch

### Memory Management
- Ownership rules
- Borrowing and references
- Smart pointers (Box, Rc, Arc)

### Data Structures
- Linked-list and tree-style data-structure patterns
- Hash-map and graph-style reference implementations

### Algorithms
- Sorting and search reference patterns
- Graph-traversal and shortest-path examples

### Object-Oriented
- `classes.vj` - Class definitions
- `inheritance.vj` - Inheritance
- `polymorphism.vj` - Polymorphism
- `interfaces.vj` - Interface implementation

### Functional Programming
- Higher-order functions
- `closures.vj` - Closures
- Map/filter/reduce-style functional operations
- `currying.vj` - Function currying

### Concurrency (future)
- `threads.vj` - Threading
- Async/await patterns
- `channels.vj` - Message passing
- `parallel.vj` - Parallel computation

### Real-World Projects
- `05WebServer.vj` - Simple HTTP server
- Parser-oriented reference examples
- `calculator.vj` - Expression calculator
- Editor-style application patterns

## Lane Contract

- Treat `examples/advanced/**` as below-GA public reference material even though the runnable lane is now camelCase-first.
- Do not route first-path GA onboarding readers here just because the naming pass is complete.
- Keep runnable examples and reference notes available for advanced exploration without presenting them as the default public product shape.
