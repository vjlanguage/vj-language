# VJ Language Module System

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Overview

The VJ Language module system provides a way to organize code into reusable, encapsulated units. It supports:

- **Module declaration** - Define a module namespace
- **Import statements** - Import functionality from other modules
- **Export statements** - Make functionality available to other modules
- **Module resolution** - Automatic path resolution for modules
- **Circular dependency detection** - Prevents infinite loading loops
- **Module caching** - Efficiently reuse loaded modules

## Syntax

### Module Declaration

```vj
module mymodule
module nested.module.name
```

### Import Statements

```vj
// Named imports - import specific exports
import { foo, bar } from "./module"

// Aliased imports
import { foo as myFoo } from "./module"

// Namespace import - bind the module to an explicit local name
import * as mod from "./module"

// Equivalent VJ module-alias import (not a JavaScript default export)
import mod from "./module"

// Module paths may be quoted or dotted identifiers.
import fs from std.fs

// Side-effect import (runs module code without importing symbols)
import "./module"
import std.fs
```

### Export Statements

```vj
// Export function declaration
export func myFunction() {
    // ...
}

// Export variable declaration
export let myVariable = 42
export const MY_CONSTANT = "hello"

// Named exports
export { foo, bar }

// Aliased exports
export { foo as myFoo }

// Re-export from another module
export * from "./other"
export * as Other from "./other"
export { foo, bar } from "./other"
```

VJ does not support `export default`. `import mod from "./module"` binds the
module namespace; it does not consume a hidden default value.

## Module Resolution

Modules are resolved in the following order:

1. **Standard Library** - Paths starting with `std:` or known stdlib names (`io`, `math`, etc.)
2. **Absolute Paths** - Paths starting with `/` (Unix) or drive letters (Windows)
3. **Relative Paths** - Paths starting with `./` or `../`
4. **Search Paths** - Configured directories to search for modules
5. **Project Root** - The root directory of the project

### File Extensions

The `.vj` extension is automatically appended if not present:
```vj
import "./math"      // Resolves to ./math.vj
import "./math.vj"   // Also works
```

## Standard Library Modules

VJ Language includes a standard library accessible via the `std:` prefix:

```vj
import { read, write } from "std:io"
import { abs, sqrt } from "std:math"
import { format } from "std:string"
```

Or using short names for common modules:
```vj
import * as io from "io"
import * as math from "math"
```

### Available Standard Library Modules

| Module | Description |
|--------|-------------|
| `io` | Input/output operations |
| `math` | Mathematical functions |
| `string` | String manipulation |
| `array` | Array utilities |
| `map` | Hash map data structure |
| `set` | Set data structure |
| `time` | Date and time functions |
| `fs` | File system operations |
| `json` | JSON parsing and serialization |
| `http` | HTTP client/server |
| `crypto` | Cryptographic functions |
| `os` | Operating system interface |

## Examples

### Basic Module

**math.vj**
```vj
export func add(a: int, b: int) -> int {
    return a + b
}

export func multiply(a: int, b: int) -> int {
    return a * b
}

export let PI = 3.14159
```

### Using the Module

**main.vj**
```vj
import { add, multiply, PI } from "./math"

func main() {
    let sum = add(10, 20)
    let product = multiply(5, 6)
    print("Sum: ${sum}, Product: ${product}")
    print("PI: ${PI}")
}
```

### Namespace Import

```vj
import * as math from "./math"

func main() {
    let sum = math.add(10, 20)
    print("PI: ${math.PI}")
}
```

### Re-exports

**index.vj**
```vj
// Re-export everything from sub-modules
export * from "./math"
export * from "./strings"
export * from "./utils"

// Re-export with namespace
export * as internal from "./internal"
```

## Circular Dependency Handling

The module system detects circular dependencies and reports an error:

```
Error: Circular dependency detected
  -> module_a.vj imports module_b.vj
  -> module_b.vj imports module_a.vj
```

To resolve circular dependencies:
1. Extract shared code into a third module
2. Use forward declarations where possible
3. Restructure module boundaries

## Best Practices

1. **One module per file** - Keep modules focused and single-purpose
2. **Explicit exports** - Only export what's needed by other modules
3. **Avoid circular dependencies** - Structure modules hierarchically
4. **Use relative imports** - For project-internal modules
5. **Use package imports** - For external dependencies
6. **Group related exports** - Use index files to re-export related modules

## API Reference

### C++20 API

The maintained embedding surface is the C++20 header API. Use the ownership
and typed-view contracts in [C++20 embedding](../api/cpp20-embedding.md);
legacy C-shaped declarations are implementation details and are not a public
module-system API.

## Configuration

The module system can be configured via `VJModuleResolverConfig`:

```cpp
VJModuleResolverConfig config = {
    .search_paths = paths,           // Array of paths to search
    .search_path_count = num_paths,
    .std_lib_path = "/usr/lib/vj/std",
    .project_root = "/my/project",
    .allow_relative = true,
    .allow_absolute = true
};
```
