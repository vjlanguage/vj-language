# `std.process` (selected C++ product)

`std.process` starts a child with explicit arguments and connects its stdin, stdout, stderr, and exit status to VJ Tasks. It is available in the selected C++ product's source and checked program paths. `std.processTypes` defines the two exported types; applications can import both from `std.process`.

```vj
import process from "std.process"
import { ReadResult } from "std.process"
```

| Call | Result | Behavior |
|---|---|---|
| `spawn(executable: string, arguments: [string], workingDirectory: string)` | `ChildProcess` | Starts the executable with separate argv elements. An empty directory inherits the caller's directory. The executable may be found through `PATH`. |
| `readStdout(child: ChildProcess, maxBytes: int)` | `Task<ReadResult>` | Reads at most `maxBytes` from stdout. |
| `readStderr(child: ChildProcess, maxBytes: int)` | `Task<ReadResult>` | Reads at most `maxBytes` from stderr. |
| `writeStdin(child: ChildProcess, data: Bytes)` | `Task<void>` | Writes the complete byte sequence. |
| `closeStdin(child: ChildProcess)` | `Task<void>` | Closes stdin. Await earlier writes before calling it. |
| `wait(child: ChildProcess)` | `Task<int>` | Returns the exit status; signal termination returns 128 plus the signal number. |
| `close(child: ChildProcess)` | `bool` | Closes the child handle and cancels its outstanding operations. |

`ReadResult` is `Data(Bytes)` or `End`. A read returns one chunk; repeat reads until `End`. `Data` preserves arbitrary bytes and does not decode text. Choose `maxBytes` from 1 through 65536. One `writeStdin` call accepts at most 16 MiB. Native admission currently supports at most 16 live children and 32 outstanding child operations per execution owner.

Child handles belong to the execution scope that created them. Scope cancellation or retirement closes the children. Awaiting a cancelled operation reports `awaited Task was cancelled`. Read and write failures reject their Tasks and surface on `await`; launch failures surface from `spawn`. Call `close` after `wait` when the handle is no longer needed.

For a child that can produce output on both streams, start stdout and stderr reads before waiting for exit. Keep draining both streams until `End` so a full pipe cannot block the child. Arguments are passed directly; shell syntax is interpreted only if the executable itself is a shell.

Runnable examples:

- [One-shot stdin/stdout exchange](../../examples/process/oneShotExchange.vj)
- [EOF and pending-read cancellation](../../examples/process/cancelAndEof.vj)

Run either with `vj run examples/process/<name>.vj`. Both examples exit with status 0 on success. The integration fixtures [round trip](../../tests/fixtures/cppProcessSource.vj) and [cancelled await](../../tests/fixtures/cppProcessCancelSource.vj) exercise the corresponding source and checked program paths.
