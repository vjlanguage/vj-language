# Utilities

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Common utility functions and data structures used throughout the compiler.

## Components

### Data Structures
- `vector.c/h` - Dynamic array
- `hashtable.c/h` - Hash table / map
- `arena.c/h` - Arena allocator for fast memory management
- `string_builder.c/h` - Efficient string building
- `buffer.c/h` - Byte buffer

### String Utilities
- `string_utils.c/h` - String manipulation functions
- `utf8.c/h` - UTF-8 encoding/decoding

### File I/O
- `file_utils.c/h` - File reading and writing
- `path_utils.c/h` - Path manipulation

### Error Handling
- `error.c/h` - Error reporting utilities
- `diagnostic.c/h` - Diagnostic message formatting

### Debugging
- `debug.c/h` - Debug utilities
- `pretty_print.c/h` - Pretty printing for AST, IR, etc.

## Design Principles
- Zero dependencies (only standard library)
- Memory-safe with clear ownership
- Well-tested and documented
- Performance-oriented

## Status
🚧 Partially implemented - Stage 1 task

## Dependencies
- Standard C library only

## Next Steps
1. Implement vector (dynamic array)
2. Implement hash table
3. Create arena allocator
4. Add string utilities
5. Write comprehensive tests
