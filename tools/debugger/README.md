# Debugger

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Debugging tools for vjlanguage programs.

## Components
- `debugger.c/h` - Main debugger implementation
- `breakpoints.c/h` - Breakpoint management
- `inspector.c/h` - Variable inspection
- `stepper.c/h` - Step-through execution

## Features
- Set breakpoints
- Step through code (step in, step over, step out)
- Inspect variables
- View call stack
- Evaluate expressions
- Watch expressions

## Usage
```bash
vj debug program.vj
```

## Commands
- `break <line>` - Set breakpoint
- `continue` - Continue execution
- `step` - Step to next line
- `next` - Step over function
- `print <var>` - Print variable
- `backtrace` - Show call stack
- `quit` - Exit debugger

## Integration
- GDB/LLDB compatible protocol
- IDE integration (VSCode, IntelliJ)
- Remote debugging support

## Status
🚧 Not yet implemented - Stage 6 task

## Dependencies
- Runtime system
- VM with debug info
- Source location tracking

## Next Steps
1. Design debug protocol
2. Implement breakpoint system
3. Add variable inspection
4. Create debugger CLI
5. Add IDE integration
