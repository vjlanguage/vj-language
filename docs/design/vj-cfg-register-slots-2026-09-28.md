# CFG temporary-value slots

`TypedCfgFunction::value_count` bounds its SSA temporary IDs. Runtime activations
store them in `DenseValueSlots`, indexed by `CfgValueId`; unavailable slots
remain uninitialized and are cleared according to CFG liveness.

The layout is defined in `engine/src/cfg_ir.rs`; storage and execution are in
`engine/src/execution.rs`. The registered
`dense_slots_address_values_by_id_and_clear_dead_slots` test covers direct
addressing, bounds and dead-slot clearing.

The linked 2026 VJBlog profiles and benchmark evidence are absent from this
checkout. Their historical CPU, throughput, latency and memory claims are not
current qualification evidence.
