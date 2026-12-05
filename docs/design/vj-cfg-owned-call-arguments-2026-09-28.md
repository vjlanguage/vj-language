# Owned call arguments in typed CFG

Each `CfgCallArgument` carries an SSA value and a `transfer` bit. CFG liveness
sets that bit only when the value is dead after the call and appears once among
the operands. The interpreter transfers eligible values into the callee frame;
otherwise it preserves the caller slot by cloning. The definitions and paths
are in `engine/src/cfg_ir.rs`, `engine/src/cfg_liveness.rs`, and
`engine/src/execution.rs`.

Registered `cfg_liveness` tests cover dead unique operands, duplicate operands
and loop backedges. The linked 2026 VJBlog benchmark evidence is absent from
this checkout, so the historical throughput, latency and CPU ratios are not
current acceptance results.
