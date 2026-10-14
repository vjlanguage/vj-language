# Current Typed-slot Request Attribution

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: one sampled ordinary application run, not a CPU cost partition or a causal performance conclusion. Rust was not modified.

## Qualified run

The retained canonical-edge typed-slot ReleaseFast product ran the ordinary source path on the fixed 19 public-read routes, concurrency 16, with 100,000 validated response bodies and headers. Startup and tier tracing were disabled. `/usr/bin/sample` observed the actual API child for three seconds at a one-millisecond interval after a one-second delay. Sampling affects execution; throughput and latency from this diagnostic are not benchmark conclusions.

Evidence: `../plan/evidence/cpp-current-typed-request-profile-2026-10-02.json`, its log, and `.sample.txt`. The retained product lives in `zig-out/performance/cpp-canonical-edge-five-2026-10-02/cpp-typed-slot-interpreter`.

## Observed execution paths

The sampled main-thread graph includes `HostLoop::run`, HTTP parsing and dispatch, `HttpService::pump`, `vj_cpp_task_scheduler_run`, and typed-slot `execute_program_step`. Database samples include SQLite SQL compilation (`sqlite3WalkExprNN`, `sqlite3WhereBegin`, and related routines). Value-store allocation and copying also appear. Nested and recursive samples overlap; do not sum inclusive entries or treat wall-clock samples as CPU percentages. One sample cannot establish the largest differential cost relative to Node.

## Database execution contract needs explicit comparison

Current source inspection identifies mixed SQL preparation behavior in the Node reference: `nodeVjblogExpressEquivalentServer.mjs` prepares health, posts, metadata/settings and public-count statements once, while its generic `readAll` and `readOne` helpers prepare each invocation in synchronous mode. The C++ SQLite connection uses `sqlite3_prepare_v2` in its query preparation helper. The reference defaults to synchronous database mode in the benchmark harness; per-result metadata, rather than the top-level VJ-only null field, is authoritative for Node mode.

Response equivalence remains established by previous runs, but these database mechanisms must be explicitly reconciled with the actual-work contract before attributing the throughput ratio solely to engine execution. Do not hide SQL compilation through a benchmark-specific cache or prepared lane. Determine actual preparation counts per route in both normal application implementations, compare lifecycle and work, and then establish the accepted equivalent baseline. This inspection does not prove that SQL preparation explains the entire gap.

## Next boundary

Collect a matched Node runtime profile and quantify actual database preparation and task/continuation work on the same fixed routes. Partition engine execution from database, transport, allocation and scheduling before selecting the next C++ redesign. Existing five-strategy measurements remain historical evidence for their disclosed workload and source revisions; this diagnostic provides no new performance gain or overall goal completion.

## Matched Node sample completed

The synchronous Node reference completed the same 19 paths, concurrency 16 and 100,000 qualified response bodies and headers. Its actual API child was sampled with the same three-second, one-millisecond command after a one-second delay. Node samples also contain `sqlite3LockAndPrepare`. SQL compilation appearing in VJ therefore cannot establish it as the differential root cause. These are sequential diagnostic runs; sampled thread counts include waiting and overlapping call stacks, and are not additive CPU percentages.

Source inspection confirms the preparation-policy distinction on `/health`, `/api/posts` and `/api/metadata`: Node consumes `healthProbe`, `posts` and `settings` statements prepared at server initialization. Additional public routes use `readAll`/`readOne`, which call `db.prepare(sql)` per invocation in sync mode. The C++ connection's preparation helper invokes `sqlite3_prepare_v2` for supplied SQL. Verify actual route operation counts before attributing the complete workload ratio or modifying the benchmark contract. Reusing statements in a reference implementation does not by itself prove a language engine advantage, and adding a VJ benchmark-only cache is not an acceptable resolution.

| Area | Current evidence | What it cannot prove |
|---|---|---|
| Response semantics | Both diagnostic runs qualified 100,000 bodies and headers | Equal internal SQL lifecycle |
| SQLite compilation | Present in both samples | Entire throughput gap comes from SQLite |
| VJ execution | Typed-step and task scheduling appear in request graph | Their differential CPU share |
| Preparation policy | Three primary Node routes reuse initialized statements | Actual per-route counts under the mixed load |

[Matched workload record](../plan/evidence/cpp-current-request-profile-pair-2026-10-02.json). Node raw result, log and native sample use `cpp-current-node-request-profile-2026-10-02` as their prefix. No product source or Rust source was modified in this diagnostic step. Overall goal remains incomplete.

## Dispatch representation candidate identified

The retained typed-slot binary's sampled `execute_program_step + 872` instruction maps to preferred address `0x1005e7094` after subtracting the sample load-address slide. Disassembly identifies this address as the opcode dispatch table load, followed by an indirect branch. Nearby code indexes the instruction array with a 144-byte stride. This establishes where a sampled hot offset lies, not a cache-miss rate or the fraction of CPU saved by a replacement. The ReleaseFast binary has no source line mapping available to llvm-symbolizer.

[Retained disassembly](../plan/evidence/cpp-current-typed-dispatch-2026-10-02.txt) includes the exact command. Current source reads `CfgBlock::instructions` directly from the owned `Function`, so the runtime loop consumes the rich CFG representation. Activation construction already uses one contiguous allocation and a program-owned pool; do not claim a new frame pool without accounting for that existing implementation.

[Lua 5.4 opcode source](https://www.lua.org/source/5.4/lopcodes.h.html) uses 32-bit instruction words with distinct operand formats. [V8 Ignition's official design introduction](https://v8.dev/blog/ignition-interpreter) describes a register-based bytecode interpreter. Transfer the separation between checked compiler metadata and an execution-specific representation; do not assume Lua's operand limits or V8's dynamic semantics fit VJ.

Next design comparison: retain rich checked CFG for validation and compilation, but derive a compact execution image owned by the typed-slot program. Evaluate fixed-width records with side tables versus a variable-width bytecode stream. Specify operand bounds, call signatures, branch/phi identity, closure captures, suspension PCs, root maps, diagnostics and invalid-input rejection before implementation. Measure image construction/startup cost as well as sustained request performance. This candidate is not selected as the proven overall root cause, is not implemented, and has no measured speedup.
