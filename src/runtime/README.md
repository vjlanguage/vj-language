# Runtime System

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Provides runtime support services for executing vjlanguage programs.

## Components
- `runtime.c/h` - Runtime initialization and management
- `memory.c/h` - Memory allocation and management
- `gc.c/h` - Garbage collector
- `types.c/h` - Runtime type information
- `exceptions.c/h` - Exception handling
- `io.c/h` - I/O operations

## Responsibilities
- Initialize runtime environment
- Manage heap memory allocation
- Perform garbage collection
- Handle runtime errors and exceptions
- Provide runtime type checking
- Manage I/O operations

## Memory Management
- Arena/bump allocator for compiler
- Heap allocator for runtime objects
- Garbage collector (mark-sweep or generational)

## Status
🚧 Not yet implemented - Stage 5 task

## Dependencies
- Core data structures
- VM (for execution)

## Next Steps
1. Design memory allocator
2. Implement GC algorithm
3. Add exception handling
4. Create runtime type system
5. Write runtime tests
