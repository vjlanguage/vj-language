# Module System Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> How to organize VJ code into modules, import declarations, and manage visibility.

## Overview

VJ's module system lets you split code across files with explicit imports and fine-grained visibility control. Each `.vj` file is an implicit module; you can also declare nested modules inline.

---

## Declaring Modules

### File-as-Module

Every `.vj` file is automatically a module. Its name is derived from the filename:

```
project/
├── main.vj          // module "main"
├── math.vj          // module "math"
└── utils.vj         // module "utils"
```

### Explicit Module Blocks

You can nest modules within a single file using `mod`:

```vj
mod geometry {
    pub func area(w: float, h: float) -> float {
        return w * h
    }

    pub func perimeter(w: float, h: float) -> float {
        return 2.0 * (w + h)
    }
}
```

### Directory Modules

For larger modules, use a directory with a `mod.vj` entry point:

```
math/
├── mod.vj           // module entry point
├── vector.vj        // math::vector
└── matrix.vj        // math::matrix
```

In `math/mod.vj`:
```vj
// Re-export submodules
export * from "./vector"
export * from "./matrix"
```

---

## Importing

VJ supports four import styles:

### Named Imports

Import specific items by name:

```vj
import std.math.{ sin, cos, sqrt, PI }
import std.io.{ println, readln }
```

Equivalent JS-style syntax:

```vj
import { sin, cos } from "math"
```

### Namespace Import

Import everything under a namespace:

```vj
import * as math from "math"

fn main() {
    let x = math.sin(1.0)
}
```

### Module-Alias Import

Bind the imported module namespace to a local name:

```vj
import handler from "./http"
```

This is not a JavaScript-style default import. VJ does not support default
exports; import individual values with named imports.

### Side-Effect Import

Import for side effects only (runs initialization code):

```vj
import "init"
```

---

## Exports

### Individual Exports

Mark declarations as exported with `export` or `pub`:

```vj
export func add(a: int, b: int) -> int {
    return a + b
}

export const PI = 3.14159

export struct Point {
    x: float,
    y: float,
}
```

### Export Lists

Export multiple items at once:

```vj
func internal_add(a: int, b: int) -> int { return a + b }
func internal_sub(a: int, b: int) -> int { return a - b }

export { internal_add as add, internal_sub as sub }
```

### Re-Exports

Forward exports from another module:

```vj
export * from "other_module"
export { specific_item } from "other_module"
```

---

## Visibility

VJ provides fine-grained visibility control:

| Modifier | Access |
|----------|--------|
| *(default)* | Private — only within the declaring module |
| `pub` | Public — visible to all modules |
| `pub(crate)` | Visible within the entire crate/project |
| `pub(super)` | Visible to the parent module |
| `pub(in path)` | Visible to a specific module path |

```vj
// Only this module can access
func helper() { ... }

// Any module can access
pub func api_function() { ... }

// Only the parent module can access
pub(super) func internal_api() { ... }

// Only modules in the same crate
pub(crate) struct Config {
    host: string,
    port: int,
}
```

---

## Scope Resolution

Use `::` to access items from a module or type:

```vj
let color = Color::Red
let result = math::sqrt(16.0)
let val = MyEnum::Variant(42)
```

---

## Circular Dependency Detection

VJ detects circular imports at load time. If module A imports module B which imports module A, the compiler reports an error:

```
Error: Circular dependency detected: A -> B -> A
```

To fix this, extract shared types into a third module that both can import.

---

## Example Project Structure

```
my_project/
├── main.vj
├── vj.build.json
├── src/
│   ├── app.vj
│   ├── config.vj
│   ├── http/
│   │   ├── mod.vj
│   │   ├── server.vj
│   │   ├── router.vj
│   │   └── middleware.vj
│   └── db/
│       ├── mod.vj
│       ├── connection.vj
│       └── query.vj
└── tests/
    └── testApp.vj
```

**main.vj:**
```vj
import src.app.{ run }

fn main() {
    run()
}
```

**src/app.vj:**
```vj
import src.http.{ Server }
import src.config.{ load_config }

export func run() {
    let config = load_config()
    let server = Server { port: config.port }
    server.start()
}
```
