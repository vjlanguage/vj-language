# Rust closure and managed heap boundary

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-05 -->

The Rust engine represents closure code and capture layout in checked CFG,
stores runtime closures and shared cells in the execution-state heap, and traces
them from frames, globals, tasks, and explicit host roots. `ManagedHeap` uses
generation-checked handles and a nonmoving mark/sweep pass. Synchronous calls
use the interpreter-owned activation stack.

Owners and probes:

- [Capture analysis](../../engine/rust/src/semantic.rs)
- [Execution state, closure invocation, and roots](../../engine/rust/src/execution.rs)
- [Managed heap](../../engine/rust/src/managed_heap.rs)
- [Native baseline closure support](../../engine/rust/src/native_baseline.rs)
- [Closure and heap tests](../../engine/rust/src/execution.rs)
- [Async capturing route test](../../engine/rust/tests/cli.rs)

Current tests cover lexical and forwarded captures, shared mutable cells,
selected native callbacks, closure roots across a pending await, and a capturing
async HTTP route. They do not establish complete application parity or every
cancellation/collection interleaving. The older benchmark and rollout records
are historical evidence, not current acceptance.

The selected ownership rule is that the execution state, rather than individual
closure values or host callbacks, defines the traced root set. Keep that rule
when changing closure representation or collection; verify new paths in the
focused runtime tests above.
