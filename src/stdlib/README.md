# Standard Library

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Provides built-in functions and modules for vjlanguage programs.

## Modules

### Core
- `core.vj` - Core functions (print, println, assert, etc.)
- `types.vj` - Type utilities and conversions

### Collections
- `array.vj` - Array operations
- `list.vj` - Dynamic list
- `map.vj` - Hash map / dictionary
- `set.vj` - Set data structure

### I/O
- `io.vj` - File I/O operations
- `console.vj` - Console input/output

### String
- `string.vj` - String manipulation
- `regex.vj` - Regular expressions

### Math
- `math.vj` - Mathematical functions
- `random.vj` - Random number generation

### System
- `os.vj` - Operating system interface
- `path.vj` - File path operations
- `process.vj` - Process management

### Network (future)
- `http.vj` - HTTP client/server
- `socket.vj` - Socket programming

### Concurrency
- `eventLoop.vj` - Node-aligned queueMicrotask / drain helpers
- `task.vj` - Owner-thread task bridge (libuv timers/IO probes)
- `thread.vj` / `channel.vj` - future

## Implementation
- Written in C for performance
- Exposed to vjlanguage via FFI
- Self-hosted stdlib in vjlanguage (future)

## Status
🚧 Not yet implemented - Stage 5-6 task

## Dependencies
- VM and runtime
- FFI system

## Next Steps
1. Implement core functions
2. Add basic I/O
3. Create string utilities
4. Build collection types
5. Write stdlib tests
