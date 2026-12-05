# Checked function catalogue admission

Status: implemented C++ component with typed-slot diagnostic verification.
Public session integration, coordinated strategy admission and application
performance acceptance remain incomplete.

## Owning boundary

The previous function vector could relocate objects borrowed by prepared
activations and asynchronous compilation. Function storage now uses a deque:
end growth preserves existing function and root-metadata addresses. The program
must still outlive every execution and compiler job that borrows it.

The new append ABI admits a fully materialized batch into the same program
identity domain. It requires an exact base count, retained checked type identities
and serialized idle execution. New bodies can reference other bodies in the
batch. Capture-layout inference applies only to new functions; old capture
contracts cannot be changed by a later constructor.

Validation and storage preparation precede publication. Failure removes the
unpublished function tail. Signature and census metadata publication uses reserved
capacity. Global layout, values and the initialization list are unchanged; no
initializer or user function executes during admission.

Configured external strategy executors are explicitly rejected. Their function
views, names, eligibility, promotion state and compiled owners require coordinated
growth before this boundary can serve those product configurations. This rejection
is an incomplete integration gate, not a permanent target limitation.

The AOT branch prepares a new tail in a separate code owner and retains previous
owners. That branch has not been executed by the diagnostic acquisition below.

## Current evidence

The diagnostic acquisition records six successful compiler/test commands:

- New append fixture, normal build.
- New append fixture with AddressSanitizer and UndefinedBehaviorSanitizer.
- Existing typed-slot interpreter suite, normal build.

The fixture covers invalid-target and stale-base rejection, forward batch calls,
shared existing globals, copied input bodies, retained layout identity and a
prepared old activation surviving 512 additions. It also checks explicit rejection
with a configured external strategy executor. This is not a suspended scheduler
task or a public REPL acceptance test.

[Commands, outputs and diagnostic input identities](../plan/evidence/cpp-checked-function-admission-2026-10-04/component-diagnostics.json) (unavailable)
are retained. This acquisition is unsealed and does not capture the complete
header dependency closure. It supports scoped diagnostics only. The original
fixture compilation failure is retained separately. All 3,399 pinned Rust/Cargo
inputs match their baseline; standard-library implementation was not changed.

The subsequent C++ review found a diagnostic ordering issue: owner-vector
allocation followed AOT source-binding records. Allocation now precedes those
records. A new host callback attempts admission during execution; it is rejected
and the unpublished index remains absent. The revised fixture passes ASan/UBSan.
[Post-review diagnostic](../plan/evidence/cpp-checked-function-admission-2026-10-04/post-review-reentrant-diagnostic.json) (unavailable)
has separate source identities; the earlier six-command capture predates this
revision and is not attributed to it.

## Remaining acceptance

1. Failure injection and closure-layout rejection; reentrancy has scoped coverage.
2. Native/AOT compilation-owner lifetime and coordinated Tiered/Trace catalogues.
3. Scheduler admission of a new root without replacing shared runtime state.
4. Incremental frontend, checked type and literal ownership; complete checking
   before effects.
5. Public session routes, source-bound acquisitions and actual five-strategy
   products, followed by equivalent application measurements.

Backend and automation benefit: retained engine state across accepted submissions.
Agent benefit: explicit admission, rollback and ownership boundaries. Placement:
engine infrastructure, with no new language feature. Complexity cost: pinned
function storage and transactional publication across runtime and compiler owners.

No startup, throughput or latency improvement is claimed for this component.
