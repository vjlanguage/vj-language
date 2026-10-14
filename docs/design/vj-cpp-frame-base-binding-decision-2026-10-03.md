# C++ Native Frame Base Binding: Design Decision

Status: implemented in the C++ direct emitter; focused native ARM64 qualification and controlled diagnostics pass. Five-policy formal equivalent read/edit qualification passes: 13 million valid responses, 200 normal exits and 600/600 individual metric gates. Independent x86 execution and unwind qualification remain open. Rust/Cargo is outside this work.

## Problem and evidence

The direct continuation emitter reloads a stable frame-array pointer from its native argument save area before every value, local, cell, initialized-flag or cursor access. The static category observer counts the emitted operations on the complete ordinary-source application. Counts describe generated code size; they do not measure executed frequency or request CPU cost.

The preceding five-policy read/edit scores remain tied to their sealed products. Observer-source diagnostics are a separate generation. Controlled reproduction below qualifies native-emission improvement; formal results qualify only the specified application contracts.

## Mature mechanisms

[LuaJIT ARM64](https://raw.githubusercontent.com/LuaJIT/LuaJIT/v2.1/src/vm_arm64.dasc) retains stable VM state in callee-saved registers across C calls. Borrow the register-lifetime mechanism, not its language or task model. The costs are register pressure, save/restore instructions and correct unwind metadata.

[V8 Sparkplug](https://v8.dev/blog/sparkplug) retains interpreter-compatible frames and maps native PCs to bytecode positions instead of continuously updating an offset. That approach can reduce position stores, but VJ's roots and asynchronous/caught exits currently consume explicit checked positions. It requires a separate publication/recovery design. Frame-base binding reduces repeated address work while leaving those consumers intact.

## Ownership and invariants

- One synchronous generated continuation invocation borrows the existing canonical value/local/cell/flag arrays and cursor storage. The runtime owns their contents and lifecycle.
- Bound registers contain array addresses only, never values or independent copies of initialization or execution state. Existing stores still update canonical storage.
- Callback code must not move or resize borrowed arrays or push/relocate activations during that invocation. Existing callback admission and borrow rules must be verified directly before implementation. GC may update values in canonical slots; it must not invalidate the borrowed slot-array addresses.
- Preserve the nine-argument external entry ABI, checked operation identity, shared-cell fallback, predecessor/phi parallel-copy semantics and cursor publication at every existing boundary.
- Preserve caller callee-saved registers on every normal, rejected-callback and boundary exit. Publish correct CFI offsets for saved registers and retain target stack alignment.
- Save-area and phi-scratch offsets must have one owner. Capacity/displacement guards must account for the expanded native frame.
- Large frame/slot displacements retain general addressing; no workload-specific bounds or selector.

## Selected implementation

The binding scope is the current LP64 ARM64 and SysV x86-64 targets with Mach-O/ELF. Windows x64 and other calling conventions require a separate ABI decision.

Bind five frequently used bases for values, locals, cells, value-initialized flags and cursor storage. ARM64 uses five available callee-saved registers; x86-64 uses its five available callee-saved general registers while preserving RBP's existing frame/CFA role. Local-initialized flags and diagnostic execution counters continue to use ordinary saved arguments. The exact target-register catalog is validated before emission.

Save original register values in the generated frame once, bind incoming pointers once, and use the bound register as the address operand for all corresponding loads/stores. Restore on the shared epilogue. Remove the previous per-access pointer reload in the owning load/store/mark helpers. Do not add a legacy selector or alternate production emitter.

Alternative: full register allocation could remove more slot traffic, but requires value liveness, spill reconciliation and root recovery and adds compilation analysis. Alternative: boundary-only cursor publication may remove more stores but changes root/failure ownership. Those remain separate decisions requiring their own evidence.

## Acceptance

1. Static counts reconcile exactly with the generated catalog; selected frame-base reloads disappear while complete checked functions remain. Save/restore expansion is reported, not hidden.
2. Validate roots under allocation, shared cells, phi cycles, callback failure, suspension/resumption and return, with interpreted/compiled correctness parity. Verify ARM64 and x86-64 metadata, register preservation and unwind contracts; source-only checks are not x86 execution proof.
3. Rebuild each of the five policies through its ordinary build flag. Repeat fixed equivalent public-read and persisted-edit cohorts, retaining every failure, absolute metric, range and confidence interval.
4. Compare against an authenticated unchanged predecessor on alternating controlled runs to establish emission/startup causality. Do not infer request CPU benefit from static counts or a different Node cohort.
5. Retire the replaced per-access address mechanism only after correctness acceptance; update the scoreboard without assigning whole-goal completion.

## Implementation checkpoint

The direct emitter binds bases 0/1/2/3/5 to X19–X23 or RBX/R12–R15. One layout owns nine saved arguments (72 bytes), five saved register values (40 bytes), and phi scratch starting at byte 112. Aligned frame size, incoming stack-argument displacements and saved-register CFI offsets use that layout. The shared epilogue restores registers and their CFI state. Base 4 and the optional opcode census remain ordinary saved arguments.

Native ARM64 Debug 62/62 and five ReleaseFast builds pass. All five products pass 155 ordinary-source contracts. Independent assembly caller sentinels inspect the actual preserved-register values on return, invocation/suspension boundaries and missing/rejecting/successful callback fixtures. These tests do not independently qualify unwind metadata or prove x86 execution. The first fixture incorrectly re-entered a returned invocation boundary; the corrected legal-entry fixture and original failed logs are retained.

Twenty alternating old/new instrumented application processes retain the complete 455-function/19,469-checked-instruction catalog. Native instructions fall 444,228 → 354,105, including the additional save/restore work; object size falls 1,848,960 → 1,499,008 bytes. Native-emission medians are 16.086896 → 14.677000 ms. Diagnostic overhead remains enabled in both lanes, so formal ordinary-source application comparisons determine product performance. No Node score is assigned by these diagnostics.

Current evidence is retained under `docs/plan/evidence/cpp-frame-base-binding-2026-10-03/`; formal acquisition and independent product-bundle verification are complete. See the [full results](vj-cpp-frame-base-binding-five-policy-results-2026-10-03.md) for all metrics and remaining limits. The preceding census and five-policy generations remain sealed and separate.
