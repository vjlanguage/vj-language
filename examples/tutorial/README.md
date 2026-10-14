# VJ Language Basic Examples

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Beginner-friendly examples for learning VJ language fundamentals.

## Examples

| File | Topic | Description |
|------|-------|-------------|
| [01HelloWorld.vj](01HelloWorld.vj) | Getting Started | Your first VJ program |
| [02Variables.vj](02Variables.vj) | Variables | Variables, constants, and types |
| [03Operators.vj](03Operators.vj) | Operators | Arithmetic, comparison, logical, bitwise |
| [04ControlFlow.vj](04ControlFlow.vj) | Control Flow | if/else, loops, match expressions |
| [05Functions.vj](05Functions.vj) | Functions | Functions, closures, higher-order functions |
| [06ArraysStrings.vj](06ArraysStrings.vj) | Collections | Arrays, strings, and their methods |
| [07Structs.vj](07Structs.vj) | Structs | Struct definitions and methods |
| [08EnumsPatternMatching.vj](08EnumsPatternMatching.vj) | Enums | Enums and pattern matching |
| [09ErrorHandling.vj](09ErrorHandling.vj) | Errors | Result type and error handling |
| [10Modules.vj](10Modules.vj) | Modules | Module system and imports |
| [13Workflow.vj](13Workflow.vj) | Workflows | Native `join all` and `choose` controls |

## Running Examples

```bash
# Build and run a specific example
$VJ_ARTIFACT_ROOT/bin/vj run examples/tutorial/01HelloWorld.vj

# Or from the project root
zig build run -- run examples/tutorial/01HelloWorld.vj
```

## Learning Path

We recommend going through examples 01-10 first, then 13Workflow.vj for the
native workflow-language path.
