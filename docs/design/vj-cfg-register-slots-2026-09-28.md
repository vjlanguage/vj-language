# CFG temporary-value slots for the replacement interpreter

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Evidence

The first qualified VJBlog cold-source route slice (16 paths, ten interleaved
pairs) is 4.06x Node CPU per validated response and 3.07x Node p95 latency.
An eight-second macOS `sample` run under the same public-route mix collected
3,883 stack samples. Its main thread accounted for 3,820 samples; the dominant
stacks run through `run_entry_to_completion`, `advance_task`,
`run_frame_until_suspend`, and `execute_instruction`. Repeated hot operations
include `HashMap<CfgValueId, RuntimeValue>::insert`, hashbrown reserve/rehash,
`RuntimeValue` cloning, and interpreter instruction dispatch. HTTP/1 and SQLite
work appear in service threads but are not the dominant sampled main-thread
path. This is profile attribution, not a controlled estimate of each function's
exclusive CPU percentage.

## Design decision

Represent each activation's SSA temporary values as a dense indexed slot array.
`CfgValueId(n)` addresses slot `n` directly. Lowering assigns dense, unique IDs
in `[0, value_count)`, and stores `value_count` on each typed CFG function.
Frames allocate that many empty slots once. Definitions fill their indexed
slot; uses read it directly. `Option<RuntimeValue>` preserves the fact that a
value defined only on another control-flow path is not available on the current
path. Async suspension keeps only values in the existing CFG liveness set and
clears other slots.

The loader validates that every result ID is unique and that all IDs form the
dense range before constructing an execution frame. The portable CFG format and
compiler ABI versions advance with the layout change so stale cached artifacts
are rejected and rebuilt through normal `vj run` behavior.

Lexical locals remain in their existing map for this change. The profile
supports removing per-instruction SSA-value hashing first; it does not yet
quantify the local-binding map's share. Array iteration state is also unchanged.

## Mature implementation comparison

- V8 describes Ignition as a register-based interpreter. Its bytecode operands
  address frame registers, and the interpreter is one tier in a pipeline that
  can later baseline-compile hot code. Source: [V8 architecture overview](https://github.com/v8/v8/blob/main/docs/overview.md).
- LuaJIT's bytecode compiler maintains a compact frame size and allocates,
  reserves, and frees registers by numeric slot. This keeps interpreter
  temporaries in directly addressed frame positions. Source: [LuaJIT bytecode
  register allocator](https://github.com/LuaJIT/LuaJIT/blob/v2.1/src/lj_parse.c).
- Go's compiler lowers into SSA, performs liveness and register allocation, and
  lays out stack slots for values that cannot remain in registers. This makes
  storage assignment an explicit compile-time property instead of a runtime
  hash lookup. Source: [Go compiler pipeline](https://github.com/golang/go/blob/master/src/cmd/compile/README.md) and
  [Go SSA register allocator](https://github.com/golang/go/blob/master/src/cmd/compile/internal/ssa/regalloc.go).

VJ adopts the narrow common mechanism justified by this profile: numeric frame
slots with explicit function layout. It does not copy a JIT tier or native
register allocator in this step. The cost is allocating slot capacity for
values in mutually exclusive CFG branches; the acceptance measurements must
check memory, not just CPU.

## Correctness invariants

1. Every lowered result ID is unique and the result-ID set is exactly
   `[0, value_count)`.
2. Every operand ID is below `value_count`; a read of an empty slot reports the
   same missing-value runtime error as before.
3. Control-flow edges and phi selection continue to use the existing typed CFG
   semantics.
4. A suspended frame preserves exactly the live SSA values required by the
   existing liveness analysis; dead slots are cleared.
5. Cache artifacts with the previous layout are rejected before execution.

## Acceptance

Run the complete engine suite, formatting, and strict Clippy. Re-run the same
16-path, ten-pair cold-source benchmark with the same fixture and Node binary.
The change is accepted only if all response checks pass, startup does not
regress materially, end-of-sample RSS remains within the two-times gate, and
throughput, p95, and CPU move in the predicted direction. Full-app parity,
first valid response, warm-artifact behavior, and peak/steady memory remain
separate open gates.

## Measured outcome and remaining attribution

The final-binary 10-pair public-route run measured VJ median throughput rising
from 4,414 to 6,814 requests/second, p95 falling from 1.301 to 0.854 ms, and
CPU per validated response falling from 0.296 to 0.214 ms. All sampled responses
and paths qualified. Throughput is still only 0.441 of Node (95% interval
0.431–0.445), and CPU per response is still 2.93x Node. The p95 ratio is 2.000x
with a 95% interval of 1.963–2.078, so its gate is unstable. End-of-sample RSS
is 1.165x Node; peak and steady-state memory remain unknown.

A second eight-second `sample` run under the same route mix no longer shows
`HashMap<CfgValueId, RuntimeValue>` in the dominant stacks. The main-thread
graph continues through interpreter frame dispatch and task advancement.
Sorted leaf stacks still include `RuntimeValue` clone/drop, SipHash, memory
allocation/free, and local-binding map access. The sample does not estimate
exclusive CPU shares, so it narrows the next search to runtime execution and
value materialization without proving one remaining function is the sole
cause. The compressed profile and both raw paired runs are retained under
`docs/plan/evidence/vjblog-public-routes-2026-09-28/`.

The next investigation compares the current interpreted CFG/task path with
V8's fast baseline tier and the mature engines' compact value/frame layouts.
It must separate dispatch, host-call conversion, clone/drop, and allocation
costs before selecting between a lower-overhead runtime value ABI, a baseline
compiler tier, or task-dispatch restructuring. No one of these is selected by
the current sample alone.
