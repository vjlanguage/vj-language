# VJ Debugger and Profiler Ownership Report

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Task:** `DBP-001`  
**Date:** 2026-07-20  
**Status:** Verified current-state inventory; extraction remains unsafe until
`DBP-002` through `DBP-005` establish the required core-owned ABI and
metadata boundaries.

## Scope and evidence

This report traces the currently shipped debugger commands and the public
profiler APIs from entry point to live runtime ownership. It is not an
extraction proposal and does not claim that either capability is already a
loadable module.

| Surface | Current entry point | Production status |
| --- | --- | --- |
| `vj debug <program>` | `src/main.cpp` calls `vj_debug_server_start(program, stdin, stdout)` | Shipped CLI command |
| `vj debug-server <port>` | `src/main.cpp` calls `vj_debug_server_start_tcp(port)` | Shipped CLI command |
| Time profiler C API | `include/vj/profiler.hpp`, implementation in `src/utils/profiler.cpp` | Public library API; no shipped `vj profile` CLI command |
| Memory profiler C API | `include/vj/mem_profile.hpp`, implementation in `src/runtime/mem_profile.cpp` | Public library API and debugger test capability; no shipped CLI command |
| Trace/export output | profiler text, CSV, JSON, flamegraph, and report-to-file APIs | Library-only output capability; no production CLI entry point |

The plan diagram's `vj profile` label is therefore a future product command,
not current behavior. `zig build` has developer-only profiling demo and parser
profiling steps; those are not released product commands.

## `vj debug` and `vj debug-server` command contract

`VjDebugServer` is created by `src/debug/debug_server.cpp`. `vj debug` stores
the program path and exchanges Debug Adapter Protocol JSON messages over
standard input/output. `vj debug-server` accepts a TCP port and exchanges the
same protocol over a socket. The observed command lifecycle is:

```text
create server -> initialize -> launch or attach -> configure breakpoints
-> configurationDone -> pause/resume/step/evaluate/inspect -> disconnect
-> detach debugger -> destroy VM and hot reload state -> destroy server
```

The server currently supports source, function, conditional, data, and log
breakpoints; stack frames; scopes; variable inspection; continue, pause, step
in/out/over; evaluation; exception filters; disconnect/terminate; and hot
reload control.

For `launch`, the server itself currently performs all of the following:

1. Reads the VJ source file and retains its contents.
2. Creates a `VjVM` and sets VM debug mode.
3. Creates and attaches a `VjDebugger` to that VM.
4. Creates an `Arena`, `Preprocessor`, LL(*) parser bridge, and `ASTProgram`.
5. Creates `TypeContext` and `SemanticAnalyzer`, registers builtins, and runs
   semantic analysis.
6. Builds IR and bytecode, loads the bytecode into the VM, then destroys the
   temporary compiler objects.
7. Creates and attaches `VjHotReload` to the same live debugger/VM session.

This proves the debug server is not merely protocol presentation code today;
it is a second owner of the compiler-to-VM launch orchestration.

## Live ownership boundaries preventing extraction

| Current object or data | Current owner/use | Why it cannot cross a backend ABI |
| --- | --- | --- |
| `VjVM *` | Stored directly in public `VjDebugServer`; used for loading, control, values, frames, and teardown | Live GC/object lifetime, execution state, and allocator ownership |
| `VjDebugger *` | Stored by `VjDebugServer`; exposes breakpoints, frames, variables, profiling controls, callbacks | Retains VM-coupled debug slots and callback state |
| `VjHotReload *` | Stored by `VjDebugServer`; attached to the debugger and VM | Shares live module/source/debug lifecycle |
| `Arena`, preprocessor, parser, AST | Constructed directly during launch | Parser/compiler-owned allocation and source identity |
| `TypeContext`, semantic analyzer, IR builder, IR, bytecode module | Constructed directly during launch | C++ implementation state and compiler pipeline ownership |
| Frame, local/global variable, and `VjValue` inspection | Debug-server handlers inspect runtime structures directly | Values and object layouts are VM/GC-owned and may be invalidated by execution or collection |
| Breakpoint and event callback state | Server-owned arrays plus debugger registrations | Requires explicit cancellation, ordering, and teardown contract |
| `VJProfiler` and `VjMemProfiler` | Concrete public structures with global/default state and report buffers | Existing public APIs expose implementation layout and report ownership rather than a versioned event boundary |

The table is the extraction blocker: moving `debug_server.cpp` into a shared
library now would pass raw VM/compiler objects across the boundary or make the
module instantiate an independent compiler/VM pipeline. Both violate the
runtime-boundary plan. `DBP-002` must define opaque sessions and fixed-layout
snapshots; `DBP-003` and `DBP-004` must move control and metadata production
behind core-owned operations before a debug backend can be extracted.

## Allocator correctness defect found during command evidence

The real `vj debug` initialize smoke initially produced a valid DAP response
and then exited with signal 139. The direct cause was in
`src/debug/debug_server.cpp`: the server released the buffer from
`vj_json_stringify()` with `vj_heap_free()`. The JSON public contract specifies
that this return value is released with standard `free()`. With the current
mimalloc configuration those allocators were not interchangeable in the core
binary, causing an invalid free after response emission.

The server now calls `free()` for that JSON buffer. This is a correction to the
documented ownership contract, not an allocator fallback or compatibility
path.

## Release baseline before diagnostics extraction

The latest `MOD-007` three-target candidate evidence is the baseline for
`DBP-008`. There is no independently loadable diagnostics backend yet, so the
core figures include debugger/profiler implementation and cannot be presented
as a backend delta.

| Target | Archive bytes | Unpacked bytes | `libvj_core` bytes | Native codegen backend bytes | Private linker bytes |
| --- | ---: | ---: | ---: | ---: | ---: |
| macos-aarch64 | 58,294,722 | 189,444,820 | 8,458,768 | 535,312 | 32,362,716 |
| linux-aarch64 | 94,701,677 | 324,908,471 | 49,659,808 | 3,354,440 | 57,687,518 |
| linux-x86_64 | 99,892,190 | 334,361,738 | 50,177,800 | 3,218,576 | 61,569,918 |

Cold/steady loader baselines recorded by `MOD-007` are 13.617/10.090 ms for
macos-aarch64 and 1.271/0.908 ms for linux-aarch64. The linux-x86_64 local
measurement is QEMU structural evidence only (30.408/25.420 ms), not native
acceptance evidence. `DBP-008` must measure core and backend loader deltas
only after real modules exist.

## Focused verification

Executed on 2026-07-20:

```text
zig build
printf '{"seq":1,"type":"request","command":"initialize","arguments":{}}\\n' \
  | $VJ_ARTIFACT_ROOT/bin/vj debug /tmp/vj-dbp-debug-smoke.vj
zig build test-utils test-mem-profile test-vm-debug
```

Observed results:

- The real CLI emitted a successful DAP `initialize` response and `initialized`
  event, then exited normally without the previous mimalloc invalid-free warning
  or signal 139.
- Time-profiler focused suite passed `18/18` tests.
- Memory-profiler focused suite passed `22/22` tests.
- VM debugger lifecycle, 15 breakpoint, stack trace, variable inspection,
  execution profiling, memory profiling, performance-counter, callback, and
  control tests all passed.

## DBP-001 conclusion

`vj debug` and `vj debug-server` are required production commands. Profiler
and trace/export facilities are public library capabilities but do not yet have
a shipped command. The current debugger directly owns live compiler and VM
objects, and profiler APIs do not yet offer a versioned event/aggregation
boundary. The next safe work is `DBP-002`, not a premature shared-library
extraction.
