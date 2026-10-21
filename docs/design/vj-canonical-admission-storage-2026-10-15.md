# Canonical body storage and transient admission graphs

Status: recorded before implementation, 2026-10-15.

Baseline: canonical-cfg-topology final producer b509fc10; exact producer SHA and
current Blog/stdlib/dataset identities are retained in the new evidence cohort.
Image functions admission is about3.5ms in the preceding instrumented samples.
Removed diagnostic counters in ordinary Blog source report two155-function
publications (386 blocks/1522 instructions/270891 vector payload bytes each) and
a470-function publication (403 blocks/1556 instructions/336879 payload bytes).
Scalar value facts are1305,1305 and1903 bytes respectively. Publication events
are not proof that all those bytes coexist or are RSS. Sixty-five full responses,
SQL digest and SIGTERM0 passed; diagnostics are excluded from performance totals.

The persistent admitted_functions vector owns a complete second CFG alongside
canonical tables. Only linking consumes it; runtime frames/body certificates
read canonical bodies. Linker copies and edits those duplicate graphs using the
already relocated canonical instruction stream.

Compare retaining/compressing those bodies, lazily caching another graph, or
keeping compact scalar storage facts while constructing ephemeral verification
graphs directly from canonical tables. Choose the last. Canonical instructions,
blocks, parameters and captures remain the only persistent body authority.
Scalar storage facts are semantic admission results needed for imported argument
checks, not tier eligibility or executable code. Linking reconstructs temporary
Functions through the same admit_cfg_function constructor on relocated tables;
never copy or patch a previously retained body. Public source publication no
longer accepts precomputed function graphs or a caller-provided skip boolean.
Transient linked admission graphs are internal publication data, destroyed when
compact facts have been extracted.

Research: LLVM distinguishes IR from analysis results and invalidates analysis
when transformations do not preserve it. Apply this to VJ: body generation owns
canonical IR; admission facts contain no IR, and rewrites/materialization refresh
scalar facts. Do not add an analysis cache.
https://llvm.org/docs/NewPassManager.html

Boundaries/invariants: keep full scalar/structural/dominance/borrow validation in
the canonical constructor. Imported identity, argument storage, canonical type,
async/result and closure checks remain; live owner pointer authentication precedes
reuse of transfer facts. Artifact complete-body/dense-root checks stay strict.
Lazy source declarations remain legal only with their semantic/lowering owner.
Source, image and AOT share one body constructor. Existing transient program-body,
capture/aggregate/host and type-completeness admission are preserved.

Lifetimes/concurrency: compact facts are owned by the same source generation;
readers never retain pointers to temporary Functions. Existing body publication
mutex/snapshot and root lifetime do not change. Refresh facts at the existing
private materialize/prepare/publication boundary before linking; do not expose
partially refreshed generations. No execution/scheduler/cancel/effect changes.

Failure/fallback: allocation or validation failure returns no published owner;
no full graph cache or old API fallback remains. Canonical construction can cost
more than copying an existing graph; startup improvement remains unknown.

Acceptance: compile-time compact storage contract; scalar/canonical imported
argument mismatches, lazy bodies, permuted blocks, closures, OOM/retry, strict
artifact roots and existing adversarial tests; product/GC Fast/Safe; read-only
C++ review; ordinary build/GA/compiler/middleware/invalidation; fresh five Blog
source/artifact/AOT rounds and four capture lanes; AOT JWT/SQL and worker.
Retain every failure and current producer/input/package hashes, raw scopes and
evidence manifest. No new Node comparison until complete replacement gate.

Disposition: core admission/linking, reducing body authorities for backend and
automation correctness and agent repair. Independent local/linked table wire
copies and transient verification graph costs remain explicit debt. Runtime
memory, startup, CPU and all independent thresholds remain unknown.

## Review refinement and current boundary

Refresh methods now allocate compact storage rows before committing any type/
layout proof fields. Extraction reserves the entire outer vector before moving
rows; an allocation failure preserves all input rows, and retry is tested. The
deferred body transaction prepares its storage row before strong literal append
and swaps it during the existing no-allocation commit. Capture and program-body
checks execute for every canonical reconstruction, including internal linked
graphs; no old skip flag or retained graph comparison API remains.

Runtime body publication keeps its existing serialization boundary. Linking and
artifact-wide refresh operate on private or quiescent generations; arbitrary
concurrent linking/refresh while another component mutates lazy tables is not
covered by these tests and remains part of the full generation concurrency gate.
Canonical table snapshots and relocation views need further consolidation.
