# Interfaces and Traits Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> How to define abstract contracts and implement them for types in VJ.

## Overview

Interfaces define a set of method signatures and optional fields that types must implement. They enable polymorphism — writing code that works with any type satisfying a contract.

---

## Defining an Interface

```vj
interface Printable {
    fn to_string() -> string;
}
```

Interfaces can require multiple methods and fields:

```vj
interface Shape {
    fn area() -> float;
    fn perimeter() -> float;
    name: string;
}
```

---

## Implementing Interfaces

Use `impl InterfaceName for Type` to implement an interface:

```vj
struct Circle {
    radius: float,
}

impl Printable for Circle {
    fn to_string() -> string {
        return "Circle(radius=" + to_string(self.radius) + ")"
    }
}

impl Shape for Circle {
    fn area() -> float {
        return 3.14159 * self.radius * self.radius
    }

    fn perimeter() -> float {
        return 2.0 * 3.14159 * self.radius
    }
}
```

---

## Interface Inheritance

Interfaces can extend other interfaces:

```vj
interface Comparable {
    fn compare(other: Self) -> int;
}

interface Sortable : Comparable {
    fn sort_key() -> int;
}
```

A type implementing `Sortable` must implement both `compare` and `sort_key`.

Multiple base interfaces are supported:

```vj
interface Serializable : Printable, Comparable {
    fn serialize() -> string;
    fn deserialize(data: string) -> Self;
}
```

---

## Generic Interfaces

Interfaces can have type parameters:

```vj
interface Container<T> {
    fn get(index: int) -> T;
    fn set(index: int, value: T);
    fn size() -> int;
}

interface Iterator<T> {
    fn next() -> T;
    fn has_next() -> bool;
}
```

---

## Using Interfaces as Constraints

Interfaces work as generic constraints to restrict which types can be used:

```vj
fn print_all<T: Printable>(items: [T]) {
    for item in items {
        print(item.to_string())
    }
}

fn find_max<T: Comparable>(items: [T]) -> T {
    let mut best = items[0]
    for i in 1..items.length {
        if items[i].compare(best) > 0 {
            best = items[i]
        }
    }
    return best
}
```

### Automatic Constraint Inference

VJ can infer constraints from how a type parameter is used:

```vj
fn sort<T>(items: [T]) {
    // Using < and > operators implies T: Comparable
    // VJ infers this automatically
    for i in 0..items.length {
        for j in i+1..items.length {
            if items[j] < items[i] {
                swap(items, i, j)
            }
        }
    }
}
```

Operators map to inferred constraints:
- `<`, `>`, `<=`, `>=` → `Comparable`
- `==`, `!=` → `Equatable`
- `.hash()` → `Hashable`

---

## Structural Typing (Duck Typing)

VJ also supports structural interface satisfaction. If a struct has all the methods an interface requires, it implicitly satisfies it — even without an explicit `impl` block:

```vj
interface Describable {
    fn describe() -> string;
}

struct Dog {
    name: string,
}

// No explicit "impl Describable for Dog" needed
fn describe(item: Dog) -> string {
    return "Dog: " + item.name
}

fn print_description<T: Describable>(item: T) {
    print(item.describe())
}
```

---

## Example: Plugin System

```vj
interface Plugin {
    fn name() -> string;
    fn version() -> string;
    fn init();
    fn execute(input: string) -> string;
}

struct LoggerPlugin {}

impl Plugin for LoggerPlugin {
    fn name() -> string { return "logger" }
    fn version() -> string { return "1.0.0" }
    fn init() { print("Logger initialized") }
    fn execute(input: string) -> string {
        print("[LOG] " + input)
        return input
    }
}

struct TransformPlugin {}

impl Plugin for TransformPlugin {
    fn name() -> string { return "transform" }
    fn version() -> string { return "0.2.0" }
    fn init() { print("Transform ready") }
    fn execute(input: string) -> string {
        return input + " (transformed)"
    }
}

fn run_plugins<T: Plugin>(plugins: [T]) {
    for plugin in plugins {
        plugin.init()
        print(plugin.name() + " v" + plugin.version())
        let result = plugin.execute("hello")
        print("Result: " + result)
    }
}
```
