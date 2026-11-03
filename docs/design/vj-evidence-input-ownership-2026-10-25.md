# Separate program identity from acquisition and replay owners

## Root cause

The v2 source inventory mixed compiler/runtime/application inputs with the
acquisition Process helper, group-retirement helper and their unit oracle.
Repairing receipt-publication cleanup therefore invalidated unchanged program
identity. Conversely, merely ignoring those changes would falsely attribute old
captures to the repaired acquisition owner.

Use three explicit identities in the v3 evidence contract:

1. Program inputs: exact producer, compiler/runtime source, checked packages and
   application/workload data. These must match the current product.
2. Acquisition inputs: exact historical tool bytes used when observations were
   captured, retained through authenticated immutable snapshots. A changed tool
   does not become the owner of an earlier capture.
3. Replay inputs: the exact current verifier files and predicates, pinned through
   final publication. The current verifier must accept the original raw behavior.

## Invariants and migration

Keep the exact original command, producer, target, raw payload member set, input
inventories and retirement records. Reused data receives a new current replay
binding with a reference to the original receipt. Never rewrite the original
payload or call it a new execution. Derive its program inventory from the original
authenticated map by excluding only the three explicitly classified acquisition
owners; compare every remaining program hash with the current product.

Every consumed script/unit-oracle input needs its exact historical source snapshot.
A current replay pins that snapshot rather than demanding that its original path
still holds old code. Application VJ/Node sources, generated artifacts, fixtures,
packages and data remain current inputs; they cannot use this exemption. Current
replay source changes still invalidate replay admission until requalification.

Migrate the one retained v2 cohort set explicitly. The active gate owner accepts
v3 manifests/bindings only; no legacy execution adapter or alternate runtime is
added. Historical JSON receipts remain authenticated provenance data. A missing
tool snapshot, changed raw member/hash, producer/target mismatch, invalid retirement
or changed program input rejects migration/replay.

This change owns verification metadata only. It changes no compiler, GC, scheduler,
fallback, host-effect or cancellation semantics. It avoids repeated product builds
and data acquisition for a checker-only repair while preserving honest provenance.
Acceptance requires negative snapshot/core/receipt tests, a current replay of all
13 unchanged VJ cohorts and fault-injected Process retirement on a real child.
