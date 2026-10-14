# Exception Handling Tutorial

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> How to handle errors in VJ using try/catch/finally and throw.

## Overview

VJ uses structured exception handling with `try`, `catch`, `finally`, and `throw`. Exceptions propagate up the call stack until caught, or terminate the program if uncaught.

---

## Basic Try/Catch

Wrap code that might fail in a `try` block and handle errors in `catch`:

```vj
fn main() {
    try {
        let result = 10 / 0
        print(result)
    } catch (e) {
        print("Caught error: division by zero")
    }
}
```

---

## Typed Catch

Catch specific error types:

```vj
try {
    let data = read_file("config.json")
    let config = parse_json(data)
} catch (e: FileError) {
    print("File error: " + e.message)
} catch (e: ParseError) {
    print("Parse error at line " + to_string(e.line))
} catch (e) {
    print("Unknown error: " + to_string(e))
}
```

Multiple `catch` blocks are checked in order — place more specific types first.

---

## Finally Block

Code in `finally` always runs, whether or not an exception was thrown:

```vj
let file = open("data.txt")
try {
    let content = file.read()
    process(content)
} catch (e) {
    print("Failed to process: " + to_string(e))
} finally {
    file.close()  // Always runs
}
```

`finally` is useful for cleanup: closing files, releasing locks, freeing resources.

---

## Throwing Exceptions

Use `throw` to raise an exception:

```vj
fn divide(a: int, b: int) -> int {
    if b == 0 {
        throw "Division by zero"
    }
    return a / b
}
```

You can throw any value — strings, structs, or error objects:

```vj
struct ValidationError {
    field: string,
    message: string,
}

fn validate_age(age: int) {
    if age < 0 {
        throw ValidationError {
            field: "age",
            message: "Age cannot be negative",
        }
    }
    if age > 150 {
        throw ValidationError {
            field: "age",
            message: "Age seems unrealistic",
        }
    }
}
```

---

## Exception Propagation

Uncaught exceptions propagate to the caller:

```vj
fn inner() {
    throw "something went wrong"
}

fn middle() {
    inner()  // Exception propagates through
}

fn main() {
    try {
        middle()
    } catch (e) {
        print("Caught: " + to_string(e))  // Caught here
    }
}
```

---

## Arithmetic Exceptions

Division by zero and modulo by zero automatically throw exceptions that can be caught:

```vj
fn safe_divide(a: int, b: int) -> int {
    try {
        return a / b
    } catch (e) {
        print("Cannot divide by zero, returning 0")
        return 0
    }
}

fn main() {
    let result = safe_divide(10, 0)
    print(result)  // 0
}
```

---

## Union Return Types (Alternative Pattern)

For recoverable errors where exceptions feel too heavy, use union return types:

```vj
struct FileError {
    message: string,
    path: string,
}

fn read_file(path: string) -> string | FileError {
    if !file_exists(path) {
        return FileError { message: "Not found", path: path }
    }
    // ... read and return content
}

fn main() {
    let result = read_file("config.json")
    match result {
        FileError(e) => print("Error: " + e.message),
        _ => print("Got file content"),
    }
}
```

---

## Best Practices

1. **Catch specific types first** — order catch blocks from most to least specific
2. **Use finally for cleanup** — don't rely on catch blocks for resource cleanup
3. **Don't catch everything silently** — at minimum, log or re-throw unknown errors
4. **Prefer union types for expected failures** — use exceptions for truly exceptional cases
5. **Throw meaningful values** — structs with context are more useful than plain strings

```vj
// ❌ Bad — swallows all errors silently
try {
    do_work()
} catch (e) {}

// ✅ Good — handles known errors, propagates unknown
try {
    do_work()
} catch (e: KnownError) {
    handle_known(e)
}
// Unknown errors propagate naturally
```
