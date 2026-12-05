# Aggregate primitive and ownership boundary

Checked record and array operations have dedicated CFG opcodes and a
component-runtime executor. Keep these language operations distinct from
effectful host calls: their checked layout/operand contract and runtime
validation belong to the executable program owner.

The remaining design decision is when aggregate values may share identity.
Preserve independent-mutation semantics, bounds and stale-handle checks. Do
not remove logical copies or let borrowed projections escape through return,
capture, storage, or suspension without an ownership/lifetime proof. A
copy-on-write backing store does not itself prove that returning the same
language handle is safe. This is a design constraint, not an implemented
ownership verifier.

Current source owners include
`engine/cpp/include/vj/component_scalar_cfg_abi.h`,
`engine/cpp/include/vj/checked_cfg_admission.hpp`, and
`engine/cpp/include/vj/component_aggregate_executor.hpp`. The earlier measured
status, startup/profile tables, and five-backend rollout checklist depended on
an absent `cpp-primitive-boundary-attribution-2026-10-02` archive and the
superseded `cpp-solution` selection model; they are removed. No current
allocation or application-performance result is established here.
