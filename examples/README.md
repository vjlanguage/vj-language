# VJ Language Examples

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../docs/design/vj-current-state-2026-10-02.md) for current entry points.

Example programs demonstrating VJ language features.

## Directory Structure

```
examples/
├── tutorial/               # Step-by-step tutorials (start here)
│   ├── 01HelloWorld.vj
│   ├── 02Variables.vj
│   ├── 03Operators.vj
│   ├── 04ControlFlow.vj
│   ├── 05Functions.vj
│   ├── 06ArraysStrings.vj
│   ├── 07Structs.vj
│   ├── 08Enums*.vj
│   ├── 09ErrorHandling.vj
│   ├── 10Modules.vj
│   ├── 11Imports.vj
│   └── 12Namespace.vj
├── advanced/               # Below-GA advanced/reference lane
│   ├── 01Generics*.vj
│   ├── 02Concurrency*.vj
│   ├── 03Traits*.vj
│   ├── 04MemoryManagement*.vj
│   ├── 05WebServer*.vj
│   ├── 06CliApp.vj
│   ├── 07*Lambda*.vj
│   ├── apiVersioning.vj
│   ├── debugReleaseConfig.vj
│   ├── functionMacros.vj
│   ├── platformSpecific.vj
│   └── preprocessorDemo.vj
├── demos/                  # Below-GA standalone demos
│   ├── hello.vj
│   ├── serverSimple.vj
│   ├── httpServer.vj
│   ├── moduleDemo.vj
│   ├── 12GameExample.vj
│   ├── 13DataStructures.vj
│   └── ...
├── workflow/               # Native VJ workflow reference examples
│   ├── README.md
│   └── nativeComposition.vj
├── modules/                # Module system examples
├── tests/                  # Test programs
├── build/                  # Build configs & C demos
├── ir/                     # IR generation examples
└── wasm/                   # WebAssembly examples
```

## Tutorial (Start Here)

| File | Topic | Description |
|------|-------|-------------|
| [01HelloWorld.vj](tutorial/01HelloWorld.vj) | Getting Started | Your first VJ program |
| [02Variables.vj](tutorial/02Variables.vj) | Variables | Variables, constants, and types |
| [03Operators.vj](tutorial/03Operators.vj) | Operators | Arithmetic, comparison, logical |
| [04ControlFlow.vj](tutorial/04ControlFlow.vj) | Control Flow | if/else, loops, match |
| [05Functions.vj](tutorial/05Functions.vj) | Functions | Functions and closures |
| [06ArraysStrings.vj](tutorial/06ArraysStrings.vj) | Collections | Arrays and strings |
| [07Structs.vj](tutorial/07Structs.vj) | Structs | Custom types with methods |
| [08EnumsPatternMatching.vj](tutorial/08EnumsPatternMatching.vj) | Enums | Pattern matching |
| [09ErrorHandling.vj](tutorial/09ErrorHandling.vj) | Errors | Result type and error handling |
| [10Modules.vj](tutorial/10Modules.vj) | Modules | Module system |
| [11Imports.vj](tutorial/11Imports.vj) | Imports | Import syntax and usage |
| [12Namespace.vj](tutorial/12Namespace.vj) | Namespaces | Namespace management |
| [13Workflow.vj](tutorial/13Workflow.vj) | Workflows | Native workflow controls |

## Advanced Examples

| File | Topic | Description |
|------|-------|-------------|
| [01Generics.vj](advanced/01Generics.vj) | Generics | Type parameters and constraints |
| [02Concurrency.vj](advanced/02Concurrency.vj) | Concurrency | Async/await and parallelism |
| [03Traits.vj](advanced/03Traits.vj) | Traits | Interfaces and trait implementations |
| [04MemoryManagement.vj](advanced/04MemoryManagement.vj) | Memory | Smart pointers and allocation |
| [05WebServer.vj](advanced/05WebServer.vj) | Web | HTTP server |
| [06CliApp.vj](advanced/06CliApp.vj) | CLI | Command-line application |
| [preprocessorDemo.vj](advanced/preprocessorDemo.vj) | Preprocessor | Conditional compilation, macros |
| [platformSpecific.vj](advanced/platformSpecific.vj) | Platform | OS and architecture detection |
| [functionMacros.vj](advanced/functionMacros.vj) | Macros | Function-like macros |
| [apiVersioning.vj](advanced/apiVersioning.vj) | Versioning | Multi-version API compatibility |

This lane remains below-GA reference material because it is not the maintained onboarding path for the current release line, even though its runnable example files and local declarations are now camelCase-first.

## Demos

Standalone programs showcasing VJ in action — see [demos/README.md](demos/README.md).
This lane is below-GA reference material because it is not the maintained onboarding path for the current release line, even though its runnable demo files and local helper names are now camelCase-first.

## Running Examples

```bash
# Build the VJ compiler first
zig build

# Run an example
$VJ_ARTIFACT_ROOT/bin/vj run examples/tutorial/01HelloWorld.vj

# Show lexer tokens
$VJ_ARTIFACT_ROOT/bin/vj lex examples/tutorial/02Variables.vj

# Start a below-GA demo lane example
$VJ_ARTIFACT_ROOT/bin/vj run examples/demos/httpServer.vj

# Start a below-GA advanced/reference lane example
$VJ_ARTIFACT_ROOT/bin/vj run examples/advanced/01Generics.vj
```
