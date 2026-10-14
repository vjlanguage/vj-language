# C++ Continuation State Publication: Investigation Contract

Status: investigation, not an implemented redesign or measured bottleneck attribution. Complete static checking remains a language requirement. Rust/Cargo is outside this work.

## Established evidence

The identity-binding study retains a complete 455-function catalog with 19,469 checked instructions, 444,228 native instructions and 1,848,960 object bytes. Its controlled old/new pairs confirm removable representation cost in the emitter. The remaining native-emission median is 16.216896 ms; that interval does not identify which generated operations dominate compile CPU or request CPU.

Current production source provides these distinct owners:

- `continuation_object_emitter.cpp`: emitted value/local loads and stores, initialized flags, cursor words, entry/resume/phi dispatch and runtime callback calls.
- `compiled_continuation.hpp`: synchronous spans of canonical frame storage and a four-word cursor snapshot. Generated callbacks cannot push the activation stack while its storage is borrowed.
- `typed_slot_interpreter.cpp`: `call_continuation_host` authenticates the checked operation using explicit block/instruction arguments, then publishes cursor state to the activation before primitive/host execution. The caller copies cursor state back after native code returns. Root-map selection reads activation position and initialized values/locals.

These are source facts, not a measured cost ranking. Removing flags or cursor writes without replacing their consumers can invalidate roots, phi entry, errors or resumed execution. CodeGraph queries selected archived evidence copies instead of the production owner, so this investigation uses the named production files directly and does not infer their dependency graph from historical copies.

## Mature mechanisms and tradeoffs

| Source | Mechanism and problem | Cost | VJ question |
| --- | --- | --- | --- |
| [V8 Sparkplug](https://v8.dev/blog/sparkplug) | Direct baseline emission retains interpreter-compatible frames and uses native-PC/bytecode mappings rather than continuously updating the bytecode offset. | Frame compatibility retains stores; PC mapping needs debugger/OSR integration. | Which VJ position writes are needed only at observable host/scheduler boundaries, and which need canonical state during root enumeration? |
| [Go SSA register allocation](https://go.dev/src/cmd/compile/internal/ssa/regalloc.go) | Register placement, spill placement and phi edge reconciliation preserve values across register pressure and control-flow merges. | More compilation analysis and target constraints. | Can bounded local register reuse reduce native expansion without slowing cold admission or breaking boundary roots? |
| [LuaJIT ARM64 VM](https://raw.githubusercontent.com/LuaJIT/LuaJIT/v2.1/src/vm_arm64.dasc) | Fixed callee-saved registers retain frame base, constants, program position and VM state across C calls. | Register save/restore, unwind rules and bounded register pressure. | Can VJ remove repeated stack loads of stable frame-array pointers while keeping the borrowed storage and external ABI? |
| [LuaJIT snapshot restoration](https://raw.githubusercontent.com/LuaJIT/LuaJIT/v2.1/src/lj_snap.c) | Snapshot exits reconstruct VM slots from constants, spill slots or registers. | Exit reconstruction, guards and precise recovery metadata. | Would boundary reconstruction repay its complexity in ordinary VJ workloads, including asynchronous exit and caught failure? |

The Go and LuaJIT links are observed source branches, not immutable VJ dependencies. These mechanisms are alternatives to compare, not a decision to transplant their runtime models.

## Next measurement and decision gates

1. Count native emission by disjoint owner categories: value/local/cell memory access, initialized flags, cursor publication, resume/phi dispatch, arithmetic/control, runtime calls and prologue/epilogue. Every native instruction belongs to exactly one category; totals must match the retained catalog. Static counts are not runtime-frequency or CPU attribution.
2. Attribute emitter work on the unchanged complete application, separately from Node scores. Preserve operation sequence, object bytes, source bindings, effects, root identity and cleanup while observing it.
3. Compare a shared canonical position owner, boundary-only publication, callee-saved frame-base binding, bounded value-register reuse and unchanged-frame direct emission. Establish failure position, predecessor/phi state, initialized roots, callback lifetime and activation relocation rules before selecting implementation.
4. Select using measured cost and compile/runtime tradeoffs. A large static category alone does not prove it is the largest request bottleneck; verify service/GC/queue costs against the actual workload.
5. After implementation, qualify compiled/interpreted root parity, shared-cell behavior, phi cycles, suspension/resumption, allocation and caught failure, then rebuild each policy and repeat equivalent ordinary-source read/write comparisons. Retain negative results and all unstable/failing gates.

[Identity-binding design and measured results](vj-cpp-native-emitter-binding-2026-10-03.md) remain a separate generation. The completed [five-policy qualification](vj-cpp-emitter-binding-five-policy-results-2026-10-03.md) changes test integration only; this investigation does not mutate its frozen product inputs or assign it unmeasured gains.
