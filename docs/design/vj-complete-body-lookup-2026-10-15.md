# Complete-body lookup capability

`CheckedSourceProgram` publishes complete bodies through its generation registry.
Executable lookup returns the published body or null without copying a lazy
semantic table. Materialization and publication remain separate operations, and
artifact admission requires missing bodies to be complete before execution.

The retained scoped acquisition covers allocation failure during lazy lookup,
canonical body identity, Fast/Safe product gates, scheduler/GC consumers and
five source/artifact execution lanes. It does not establish general replacement
correctness, AOT Blog performance, memory acceptance or Node parity. Evidence:
`docs/plan/evidence/complete-body-lookup-20261014T175813Z/`.
