# C++ Continuation Dispatch Lowering

Status: implemented; native ARM64 focused Debug 62/62, five ReleaseFast builds and 155 ordinary-source gates pass. Twenty alternating controlled diagnostics are independently replayed; matched native-emission new/old median is 0.965030 (95% interval [0.949719, 0.992075]). Equivalent five-policy read/edit acquisition and independent replay validate 13 million responses, 200 normal exits, 180 bootstrap intervals and 600/600 individual gates. Qualification is limited to these fixed native ARM64 contracts. Rust/Cargo inputs are outside this work.

## Evidence and mechanism

The sealed frame-base-binding catalog emits 73,417 explicit resume-dispatch instructions among 354,105 explicit native instructions. Its separate historical cohort has a 14.677 ms instrumented native-emission median; this generation remeasures the old lane at 14.837187 ms. Static instruction counts identify removable compiler expansion, not executed frequency or request CPU share. The old emitter always builds binary comparison trees for block, resume and phi-predecessor choices, even when their integer identities are dense.

[Go's switch lowering](https://go.dev/src/cmd/compile/internal/walk/switch.go) selects tables using minimum case count and density, retaining binary search for sparse identities. [LLVM switch lowering](https://llvm.org/doxygen/SelectionDAGBuilder_8cpp_source.html) also distinguishes table selection from bounds and indirect branch emission. VJ will use eight cases and at least one occupied slot per four entries as an initial generic code-size policy. This policy is independent of workload names and execution strategy.

## Ownership and invariants

The compiler owns immutable per-dispatch relative tables in its code object. They contain signed 32-bit label differences from the table base; no process addresses, frame pointers or managed values are retained. One synchronous continuation borrows the canonical frame under the existing nine-argument ABI. No cursor, callback, root, phi, initialized-slot, failure or boundary contract changes.

Subtract the minimum unsigned key from the full 64-bit key and reject any unsigned index greater than or equal to the table width before accessing memory. Underflow rejects keys below the minimum, including invalid large cursor words. Holes target the shared failure label. Table targets are precisely the same labels as the prior comparison tree. Every admitted block/resume/predecessor key retains its prior behavior. Small and sparse maps retain comparison lowering as part of one normal switch-lowering owner.

ARM64 uses a nearby ADR table base, signed scaled offset load, base addition and BR. SysV x86-64 uses RIP-relative LEA, signed scaled offset load, base addition and indirect JMP. The adjacent table is never reached through fallthrough: bounds exits or an indirect branch always precede it. After object assembly, the compiler verifies each table-bearing function's resolved start/end offsets and rejects a span larger than INT32_MAX. All table bases and targets are inside that function, so every signed table difference fits. Generic four-byte data fixups alone are insufficient to enforce signed range. The existing unsupported-target rejection remains.

## Costs and acceptance

Tables add read-only code-object data and indirect branches. Report table count/bytes separately from explicit emitted instructions; an instruction-count reduction alone is not a startup or throughput result. Bounds and holes are mandatory. Independent physical caller register preservation and unwind limitations remain as recorded by the frame-base binding decision.

Qualify dense/nonzero/sparse identities, holes, out-of-range and high-bit keys, phi parallel copies, legal resume positions, callbacks, suspension/return and census parity. Rebuild through the normal flags for all five policies. Only controlled alternating ordinary-application diagnostics can support emission causality; separate equivalent Node read/edit cohorts establish product gates. Keep all failures and preceding generations sealed. Do not claim an improvement before measurement or omit complete checking/functions to obtain it.
