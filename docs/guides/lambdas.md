# Lambda Expressions Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> How to write anonymous functions, closures, and higher-order functions in VJ.

## Overview

Lambda expressions (also called anonymous functions or closures) let you define functions inline without giving them a name. They're useful for callbacks, functional-style operations, and capturing surrounding state.

---

## Basic Syntax

### Single Expression

```vj
let double = (x: int) => x * 2
let add = (a: int, b: int) => a + b
```

### Block Body

For multiple statements, use braces:

```vj
let greet = (name: string) => {
    let message = "Hello, " + name + "!"
    print(message)
    return message
}
```

### No Parameters

```vj
let say_hi = () => print("hi")
```

---

## Type Annotations

Lambda types follow the pattern `(ParamTypes) -> ReturnType`:

```vj
let op: (int, int) -> int = (a, b) => a + b
let check: (int) -> bool = (x) => x > 0
let action: () -> void = () => print("done")
```

---

## Higher-Order Functions

Pass lambdas as arguments to other functions:

```vj
fn apply(f: (int) -> int, value: int) -> int {
    return f(value)
}

fn main() {
    let result = apply((x) => x * 3, 10)
    print(result)   // 30
}
```

### Common Patterns

```vj
import * as arrays from "std.array";

func mapInts(values: [int], transform: func(int) -> int) -> [int] {
    mut result: [int] = []
    for value in values {
        result = arrays.push(result, transform(value))
    }
    return result
}

let nums = [1, 2, 3, 4, 5]
let doubled = mapInts(nums, (x: int) => x * 2)
```

Array instance methods such as `.map`, `.filter`, and `.reduce` are not part of
the current language contract. Higher-order collection helpers must be ordinary
typed functions until a generic collection API is implemented.

---

## Closures — Capturing Variables

Lambdas capture variables from their enclosing scope:

```vj
fn make_adder(n: int) -> (int) -> int {
    return (x) => x + n    // captures 'n'
}

fn main() {
    let add5 = make_adder(5)
    let add10 = make_adder(10)
    print(add5(3))    // 8
    print(add10(3))   // 13
}
```

### Mutable Captures

Closures can capture and mutate state:

```vj
fn counter() -> () -> int {
    let mut count = 0
    return () => {
        count = count + 1
        return count
    }
}

fn main() {
    let next = counter()
    print(next())   // 1
    print(next())   // 2
    print(next())   // 3
}
```

---

## Returning Lambdas

Functions can return lambdas:

```vj
fn multiplier(factor: int) -> (int) -> int {
    return (x) => x * factor
}

fn compose<A, B, C>(
    f: (B) -> C,
    g: (A) -> B
) -> (A) -> C {
    return (x) => f(g(x))
}

fn main() {
    let triple = multiplier(3)
    print(triple(7))  // 21

    let add1 = (x: int) => x + 1
    let double = (x: int) => x * 2
    let double_then_add1 = compose(add1, double)
    print(double_then_add1(5))  // 11
}
```

---

## Storing Lambdas

Assign lambdas to variables or struct fields:

```vj
struct Button {
    label: string,
    on_click: () -> void,
}

fn main() {
    let btn = Button {
        label: "Submit",
        on_click: () => print("Clicked!"),
    }
    btn.on_click()  // Clicked!
}
```

---

## Immediately Invoked Lambda

Call a lambda right where it's defined:

```vj
let result = ((x: int) => x * x)(5)   // 25
```

---

## Practical Examples

### Event Handler

```vj
fn on_event(name: string, handler: (string) -> void) {
    print("Registering handler for: " + name)
    handler(name)
}

fn main() {
    on_event("click", (event) => {
        print("Handling " + event)
    })
}
```

### Pipeline

```vj
fn pipeline(value: int, steps: ((int) -> int)[]) -> int {
    let mut result = value
    for step in steps {
        result = step(result)
    }
    return result
}

fn main() {
    let result = pipeline(2, [
        (x) => x + 10,    // 12
        (x) => x * 3,     // 36
        (x) => x - 6,     // 30
    ])
    print(result)  // 30
}
```

### Sorting with Custom Comparator

```vj
fn sort_by<T>(items: [T], compare: (T, T) -> int) {
    // ... sorts items using the comparator
}

fn main() {
    let names = ["Charlie", "Alice", "Bob"]
    sort_by(names, (a, b) => {
        if a < b { return -1 }
        if a > b { return 1 }
        return 0
    })
    // names is now ["Alice", "Bob", "Charlie"]
}
```
