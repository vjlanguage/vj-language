# Compact Typed-slot Execution Image

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: rejected after implementation and equivalent measurement; candidate removed from production. See [the measured result](vj-cpp-compact-execution-image-five-result-2026-10-02.md). The design below records the tested proposal, not the current execution architecture. C++ only. Checked CFG remains the common validation and compiler contract across the five explicit strategies.

## Evidence and scope

The current sampled typed-slot request binary dispatches directly from 144-byte `Instruction` records. Source contains opcode/scalar fields, three owning vectors (call arguments, captures, phi inputs), and diagnostic/host fields in each record. This is a representation candidate, not proof that instruction data density is the dominant CPU cause. Existing frames already use contiguous storage and a program-owned allocator pool.

## Format comparison

| Format | Benefit | Cost | Decision |
|---|---|---|---|
| Current rich CFG objects | Shared compiler representation | Large instruction stride, per-record container metadata | Retain as checking input, retire from hot dispatch |
| Variable-width bytecode | Small common operations | Decoder, variable PCs, wide operand encodings, resume/root remapping | Defer pending fixed-width evidence |
| Fixed-width execution records with side tables | Stable instruction identity, full operand widths, simple dispatch | Additional producer work and side-table access | Tested, then rejected |

Lua's [32-bit instruction formats](https://www.lua.org/source/5.4/lopcodes.h.html) demonstrate execution-specific encoding; [V8 Ignition](https://v8.dev/blog/ignition-interpreter) demonstrates register bytecode. Borrow separation of compiler metadata and execution data, not their exact limits or semantics.

## Record and ownership contract

Target a 32-byte trivially copyable record: opcode and result scalar type, reserved alignment, result/left/right value IDs, one opcode-specific 32-bit operand, a full 64-bit immediate, and a 32-bit side-table identity. Static layout assertions must verify actual size. Do not truncate register, function, local, global or source identities to 8 or 16 bits. The opcode-specific operand selects local/global/function identity only where applicable.

The typed program owns execution blocks and metadata tables. Call arguments, capture descriptors, phi inputs, host identity, result type identity and diagnostic locations remain immutable side metadata, referenced by bounds-checked producer-generated indices. No execution record owns a vector or a borrowed external pointer. Metadata lifetime equals the installed function body. No serialization of implementation pointers.

## Producer and failure rules

Validate the supplied CFG before generating execution records. Publish a complete body atomically at the existing single-owner materialization boundary; failure must leave the previous declaration/body state valid. All opcodes must have explicit encoding and execution behavior. Checked-program validation and error messages cannot disappear as a density optimization. Reject overflow in total record counts, side-table ranges and allocation sizes. Preserve full immediate bit patterns.

Existing rich CFG may remain transiently during migration for root-map production and other compiler consumers. The final typed execution owner must not keep permanent duplicate executable paths or select rich/compact dispatch based on benchmark input. Measure transient and retained memory separately before removing rich metadata that other strategies still need.

## Control flow, roots and lifetime

Preserve block IDs and instruction ordinal identity initially. An activation stores its current block and ordinal, so suspension/resumption, pending results and root maps refer to the same semantic boundary after replacement. Phi values remain read simultaneously before destination writes, with edge-specific incoming identities. Roots must refer to initialized values and locals at existing host-call and suspension boundaries. Mutable captures retain shared cell identity and escaping closure lifetimes. Host calls keep result/type/source context for diagnostics.

Function materialization may update one function image; no live activation may retain an invalidated pointer or span. Existing program and scheduler ownership must prevent concurrent mutation during stepping. Indirect calls still validate dynamic closure identities; static encoding does not license removing dynamic safety checks.

## Migration and acceptance

Implement the execution-image owner in the typed-slot backend, encode every checked opcode, then replace the whole interpreter instruction fetch/dispatch path. Preserve the native, tiered, trace and AOT strategy contracts. Verify malformed input, full-width IDs/immediates, arithmetic, branches/phis, globals, host calls, direct/indirect calls, captures, async suspension and root lifetimes with existing suites plus focused regressions. Ordinary `vj run` application correctness must qualify before performance claims.

Retain the preceding canonical-edge five-strategy binaries as the comparison control. Run controlled old/new typed-slot pairs and all five current VJ/Node strategies with fixed sources, build flags, data, routes and loads. Include image construction cost in cold startup and normal execution in throughput, p95, CPU/response and memory. Density alone is not success; if there is no verified overall benefit, revise the design rather than advertise a smaller record as goal progress. Warm artifacts and broader application/lifecycle gates remain required for the overall language goal.
