# Canonical source body publication transaction

Status: Implemented and scoped verified; complete deferred-pipeline acceptance remains unknown.

## Root cause and design boundary

Source body publication appends literal/capture resources before all validation
and allocation finish. It then replaces the lazy canonical body before allocating
its immutable snapshot. OOM or structural rejection can therefore expose partial
canonical state, duplicate resources on retry or leave a complete descriptor with
no immutable snapshot. Transfer-root row updates also allocate independently.

This runtime-core correction serves long-lived backend and automation programs.
One explicit source commit improves agent diagnosis and verification without a
new API, selector or second runtime. Component call-site activation and lowering
job settlement are distinct publishers and are not certified by this change.

## Comparison and invariants

Prepare the relocated body, snapshot and available transfer-root rows locally.
Validate relocation before appending resources. Reserve capture/type and snapshot
index storage before literal append. Make literal append itself strongly
exception-safe: copy the added strings locally before reserve and commit them
with non-throwing moves. This also supports an aliased source span. After that
append succeeds, publish captures/types, roots, body and snapshot with operations
that cannot allocate. Existing pools are not copied for every body.

This uses the content-preservation principle of
[Rust Vec::try_reserve](https://doc.rust-lang.org/std/vec/struct.Vec.html#method.try_reserve)
with VJ's existing C++ containers and ownership. Whole-pool copy/swap was rejected
because it repeats unrelated program resources for every first body. Capacity and
empty snapshot-index scaffolding may change after an unsuccessful reservation;
canonical resource counts/identities, body, snapshot and root contents do not.

The source publication mutex covers the transaction, with the existing transfer
facts mutex held during row preparation/commit. Root rows are updated only when
the source already owns an indexed transfer catalogue; declaration-only artifact
owners continue to recompute complete admission later. Moves/swaps of prepared
metadata and trivially copied capture entries complete the final commit. Type
traits verify body move and capture copies cannot throw. No user effects, runtime
heap roots or frame values participate. Original bad_alloc propagates to the
existing task/tier owner. Structural rejection leaves canonical state unchanged.
Generation authentication, GC, host effects, cancellation and shutdown are unchanged.

## Verification and remaining boundaries

Before implementation, sweep allocations in publication of a valid deferred
String body with existing literals and private literal/capture resources. Require
all failed points retain the lazy body, original resource counts and no snapshot;
retry must publish exactly once and preserve canonical identity on repeated calls.
Check complete transfer facts when indexed. Verify standalone root-row updates
preserve both rows on OOM. Test structural-invalid relocation without resource
changes. Use final Fast/Safe, guarded product and owner/compiler-owner/middleware/
Blog GA plus fresh ordinary workload and source/artifact startup evidence.

Lowering registries currently convert exceptions to cached errors, and component
call-index activation still has its own staged/publication ordering. Inspect those
owning boundaries next; source-transaction evidence must not be promoted to a full
deferred-pipeline or replacement-correctness claim. Node comparisons remain disabled.

## Current evidence

Evidence: `../plan/evidence/source-body-transaction-20261014T163825Z/`.
The pre-change allocation fixture failed on retained resource counts. Final
always-active ReleaseFast and ReleaseSafe recover all 20 failed publication
allocation points, retain original resources/body/snapshot/root contents, and
publish once on retry. Both standalone root-row failure points, aliased literal
append and structurally invalid relocation pass. C++ review has no unresolved
findings; clang-tidy/cppcheck are unavailable.

Guarded product build, final-binary product/compiler owner and middleware checks,
and full Blog GA pass. Five ordinary source Blog rounds validate 325 responses;
the distinct GC-policy window validates 2048 successes and one expected denial,
with four collection attempts. Required response and logical SQL oracles and
normal shutdown pass. Five source-cold and five fresh checked-artifact rounds
pass their scoped health/schema/header/shutdown checks. Linked binary, source,
package, configuration, raw outputs and SHA-256 manifests are retained. These
are correctness and attribution acquisitions, not Node comparison scores or
complete replacement performance acceptance.
