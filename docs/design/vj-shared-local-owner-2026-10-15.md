# Source-owned shared-local frame facts

Status: Implemented and verified at the scoped boundaries below. Full replacement acceptance remains incomplete.

## Confirmed boundary and alternatives

Component shared-local admission separately copies captures and scans raw mutable
source body vectors. Canonical deferred publication replaces those vectors under
another mutex. The scanner can mix publication moments or race vector replacement.
It also caches a lazy declaration's provisional bitmap and later only appends
zeros, losing shared flags when that body becomes executable. Scanning live
runtime closure-site vectors repeats canonical information and adds another
mutable reader boundary.

This core ownership correction serves backend/automation closures, consistent GC
roots and promotion. Agent verification follows the source publisher's existing
mutex and complete-body prerequisite. There is no new selector or alternate
runtime. Net performance effects remain unknown.

[CPython cell documentation](https://docs.python.org/3/c-api/cell.html) separates
shared cell identity from its contents; VJ likewise must choose cell versus value
storage before freezing frames. Refreshing live frames when a later body appears
is rejected. Copying all bodies and captures into each frame admission is also
rejected. Read canonical bodies/captures under one source publication lock and
return only the requested bitmap. Incoming lambda capture modes come from the
immutable checked lowering owner, independent of creator-body execution order;
linked components resolve that owner through authenticated package identity.

## Invariants, lifetime and concurrency

A lazy declaration cannot publish or cache shared-local facts. The source owner
checks the requested body and traverses canonical capture ranges under its
materialized-body mutex. It allocates only the requested local bitmap, validates
relevant identities and commits the output after preparation. OOM leaves cached
admission unset and retryable. No runtime closure site is a sharing authority.

Checked lambda capture slots are parameter-count plus the original capture index,
matching CFG lowering. Global bindings do not become local shared cells. Sealed
local-lambda metadata and retained global checked capture metadata are immutable
for the generation. Read lexical facts before the canonical table lock; do not
hold a source publication lock while acquiring compiler typed-body locks.
Component shared-state mutex then source publication mutex is the read order;
source publication never acquires component shared-state locks. No user effects,
frame values, GC allocation or host handles participate in metadata admission.
Complete-body facts are cached before plan freeze and reused by all tiers.
Artifact image shared bits remain authenticated facts for complete artifact bodies.

This does not certify arbitrary externally supplied partial package owners whose
future incoming captures are undeclared. Wider checked-package/lexical sharing
and nested/global/async closure acceptance must be reconciled explicitly.

## Migration and checks

Replace the component scanner with source-owned bitmap admission and checked
lambda input metadata; remove duplicate runtime-site scanning and provisional
zero-padding. Preserve the authenticated image path and existing frame layout.
Verify provisional failure/retry, bitmap OOM, canonical source/target flags and
concurrent first publication versus readers. Retain failed acquisitions and
current source/configuration/binary identities. Run guarded Fast/Safe, ordinary
owner/compiler-owner/middleware/Blog GA, source/artifact startup, GC-window and
package invalidation checks. Complete replacement and Node comparisons stay gated.

## Real-program discovery before final implementation

The new nested/global mutable-capture source fixture failed before main with
`deferred lambda identity disappeared before publication`. Discovery records
retained pointers to temporary identity maps; global_lambdas was moved into
the retained context before the pointer was queried. Local vector movement
happened to preserve element addresses, while the moved-from global map was
empty. Remove these temporary owner pointers and resolve each descriptor by
its global/function owner in the already-retained context. No fallback to the
moved-from owner is allowed. Preserve function/lambda numbering, graph lifetime
and duplicate checks. Rebuild and require the full global/nested fixture, source
and fresh artifact, before accepting this correction.

### Artifact admission diagnostic

The retained real capture fixture passes source execution after the global identity owner fix, but artifact acquisition fails its full-program SSA anchor validation. Before changing any lowering behavior, admission will identify the function, SSA value, graph root, expected storage, and admitted storage. The validator remains strict. The failure and producer identity are retained under `pre-anchor-diagnostic/`. This diagnostic does not count as correctness acceptance.

### Demand-driven artifact frame authority

The diagnostic producer builds the real fixture successfully, but restored `makeCounter` fails with no frozen shared binding. Its complete body exists while its optional serialized frame is empty: the artifact producer intentionally materializes entry and initializer frames only. Hydration currently expands this missing frame to a zero bitmap and accepts it as complete shared-local authority. A missing optional frame must instead demand the same canonical complete-body capture bitmap used by source execution. Only a present serialized frame can supply frame binding facts. No eager whole-program frame traversal or alternate execution path is introduced. Retain the failed artifact and verify the unchanged real fixture in both lanes. The earlier anchor failure remains unexplained historical evidence, pending repeated fresh builds; diagnostic-only edits cannot claim to fix it.

## Current scoped acceptance

Always-active Fast and Safe pass the provisional-failure/retry, publication-lock reader, strong bitmap output, lexical/range and source/target direction checks. The final GA producer passes five fresh acquisitions of the unchanged real VJ fixture: separate mutable counters, forwarded nested shared cells, and a global lambda observe all 300 asserted rounds in source and explicit artifact execution (1,500 rounds per lane across acquisitions). `scripts/checks/product/check_vj_shared_capture_owner.sh` makes the real regression directly reproducible. The optional empty image-frame fix restores canonical shared-local authority without eagerly constructing other function frames. Incremental C++/shell review has no findings; no sanitizer claim.

Current owner/compiler-owner/middleware, full Blog GA, five Blog acquisitions (325 validated responses), configured GC window (2,049 validated responses; four collection attempts), separate five-round source/artifact startup, and two-mutation package invalidation pass. Exact commands, source identities, current producer hash and raw failures are retained in `docs/plan/evidence/shared-local-owner-20261014T173421Z/`. The earlier SSA anchor disagreement was not reproduced by the diagnostic producer or five fresh acquisitions of the final producer; its cause remains unknown. Diagnostic-only changes do not claim a fix for that failure. Net speed/memory effect, full runtime correctness and all Node performance acceptance remain unknown.
