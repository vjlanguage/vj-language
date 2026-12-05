# Dense local slots in typed CFG

`TypedCfgFunction` stores a dense `local_count`, and each `CfgLocal` pairs its
function-local `LocalSlotId` with the source-facing `LocalBindingId` and type.
`slot_for_binding` resolves the binding during frame setup. The interpreter
stores locals in `DenseLocalSlots` in `engine/src/execution.rs`.

This preserves source binding identity for diagnostics while runtime local
access uses bounded numeric slots. The owner and layout are defined in
`engine/src/cfg_ir.rs`; the interpreter setup and execution are in
`engine/src/execution.rs`.

The linked 2026 cold-source benchmark evidence is absent from this checkout, so
its route ratios and memory measurements are not asserted here. CFG and runtime
tests remain the semantic acceptance boundary; this page does not establish
whole-application parity or current performance.
