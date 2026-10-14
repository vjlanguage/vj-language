# API Documentation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Detailed API reference for vjlanguage internals and standard library.

## Contents

### Compiler API
- `lexer.md` - Lexer API documentation
- `parser.md` - Parser API documentation
- `semantic.md` - Semantic analyzer API
- `ir.md` - Intermediate representation API
- `codegen.md` - Code generator API

### Runtime API
- `runtime.md` - Runtime system API
- `vm.md` - Virtual machine API
- `gc.md` - Garbage collector API
- `memory.md` - Memory management API

### Standard Library
- `core.md` - Core functions
- `collections.md` - Collection types
- `io.md` - I/O operations
- `string.md` - String operations
- `math.md` - Mathematical functions

### Utilities
- `data_structures.md` - Internal data structures
- `utilities.md` - Utility functions
- `cpp20-embedding.md` - C++20 embedding API and downstream porting

## Format
- Markdown format
- Function signatures
- Parameter descriptions
- Return values
- Usage examples
- Related functions

## Generation
Documentation can be generated from source code comments using:
```bash
make docs
```

## Status
The maintained embedding surface is C++20. The API reference is still being
expanded, while the migration checklist remains authoritative for the
remaining public-API deletion and release gates.

## Next Steps
1. Document APIs as they are implemented
2. Set up documentation generation
3. Create comprehensive examples
