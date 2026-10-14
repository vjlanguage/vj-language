# Tests - Utilities

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Test suite for utility functions and data structures.

## Test Categories

### Data Structures
- `test_vector.c` - Dynamic array tests
- `test_hashtable.c` - Hash table tests
- `test_arena.c` - Arena allocator tests
- `test_string_builder.c` - String builder tests
- `test_buffer.c` - Buffer tests

### String Utilities
- `test_string_utils.c` - String manipulation
- `test_utf8.c` - UTF-8 encoding/decoding

### File Operations
- `test_file_utils.c` - File I/O
- `test_path_utils.c` - Path operations

### Error Handling
- `test_error_reporting.c` - Error reporting
- `test_diagnostics.c` - Diagnostic formatting

## Running Tests
```bash
zig build test
```

## Coverage Goal
95%+ code coverage for utilities

## Status
🚧 Partially implemented - Stage 1 task
