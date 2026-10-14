# Intermediate Representation (IR)

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Transforms AST into a lower-level, platform-independent representation suitable for optimization and code generation.

## Components
- `ir.c/h` - IR data structures
- `builder.c/h` - IR builder/generator
- `instructions.c/h` - IR instruction definitions
- `basic_block.c/h` - Basic block management
- `cfg.c/h` - Control Flow Graph construction
- `ssa.c/h` - SSA (Static Single Assignment) form

## IR Form
- Three-address code or SSA form
- Basic blocks with control flow graph
- Type information preserved

## Instruction Categories
- Arithmetic: add, sub, mul, div, mod
- Comparison: eq, ne, lt, gt, le, ge
- Logical: and, or, not
- Memory: load, store, alloc
- Control: jump, branch, call, return
- Type conversions: cast, convert

## Status
🚧 Not yet implemented - Stage 4 task

## Dependencies
- Semantic analysis (validated AST)
- Type system

## Next Steps
1. Design IR instruction set
2. Implement IR builder
3. Create CFG builder
4. Add SSA construction
5. Write IR tests
