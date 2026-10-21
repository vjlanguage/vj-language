# Required package owner section admission

Status: design recorded before implementation, 2026-10-15.

The current ordinary v13 encoder always writes a package owner section. The
decoder treats zero bytes as absent and reads the section magic before proving
four bytes exist. Integrity authentication proves byte identity, not section
structure. A re-signed malformed package exposes this independent boundary.

Boundary and invariants: validate the required v13 section size (at least its
eight-byte magic/count prefix) after the enclosing sizes are proved and before
decoding any certificate or entering either identity-only or full owner restore.
Zero and 1–7 byte sections fail deterministically. A valid minimum prefix still
undergoes count/record checks in the existing owner decoder.

Compare length-bounded container admission with deferring validation to the
identity/full decoders: early admission is shared by both and prevents reads
outside the declared span. LLVM bitcode's wrapper publishes an offset and size
for its contained stream; VJ applies explicit section bounds to its own format:
https://llvm.org/docs/BitCodeFormat.html#bitcode-wrapper-format
This does not adopt LLVM bytecode, add an adapter or alter the runtime model.

Lifetimes/concurrency: borrowed immutable spans remain bounded by caller-owned
artifact bytes; no additional object, cache, ownership or synchronization.
Failure: return no Loaded/component with a stable truncated-owner diagnostic.
No execution, fallback to source, or repair of incomplete owner metadata.
Migration: valid current packages keep the wire format; v13 packages lacking
mandatory owner data are rejected. Older versions are not acceptance evidence
and no new compatibility path is added. Physical storage convergence remains
unfinished and must preserve package-local type/relocation identity.

Checks: re-sign artifacts with all owner sizes 0–7, adjust both envelope and
section lengths so integrity/envelope checks pass, assert rejection in normal
and owner-restoration modes for normal/AOT package flags (32 cases). Include
valid ordinary/AOT controls and malformed eight-byte zero-count controls.
Run Fast/Safe product suites, C++ review, fresh ordinary product build, package
invalidation and real Blog source/artifact/AOT and shared-capture gates.

Disposition: core checked artifact boundary, useful to backend/automation
package deployment and agent-verifiable diagnostics. Constant-time check and
no new runtime paths; quantified performance improvement is unknown.

## Independent-owner failure: historical certificate hypothesis

This hypothesis was superseded by the raw-table root mismatch verified below.

The first positive full-owner control failed before any malformed-section
mutation: the counter certificate retained zero value roots, while decoded
tables expose three. Ordinary restore skips these owner certificates, hiding
the mismatch. Evidence: green-control-diagnostic.stderr.

Before implementation: encode owner certificates and transfer facts from the
complete owner tables using the same admission authority as the linked artifact
certificate. Retire the lowering-context selector and publication-certificate
reuse/fallback branch. Previously published certificates may describe an earlier
body state and are not the generation proof for the encoded table bytes.

The local owner retains its own type words, symbols and package identity. The
new proof is computed in that domain, without replacing it by linked indices.
All table/type checks must complete before encoding the owner record; an error
rejects artifact publication. No runtime fallback, duplicate proof owner or new
cache. Encoding is serialized by the existing materialization boundary; no new
concurrency/lifetime contract. Additional encoder cost is unknown and correctness
takes precedence. Valid controls must restore full owner and execute the counter
result, as well as preserve normal identity-only loading.

## Root-cause refinement before source-publication change

Recomputing certificates alone still fails the full-owner control. Inspection
shows the reported zero roots belong to raw tables, not the function certificate:
source admission permits an absent annotation-root vector and derives complete
transfer facts; independent image admission requires dense raw roots. Thus two
publication paths disagree on an accepted checked table.

Seal absent value/local roots from already-validated local transfer facts at the
source publication boundary, after optional rewrites and their final admission.
Do not weaken image certificate validation or overwrite explicit anchors. Skip
unmaterialized lazy declarations. Check inferred fact dimensions before copying;
error aborts publication. Filled vectors use the existing graph's type-word
domain and belong to the same generation, no linked/global namespace.

The source owner is not yet visible, so publication remains transactional and
no reader/concurrency change is introduced. Allocation failure leaves no owner
published. Image restore retains strict validation; no repairing malformed
serialized roots. The real compiler's existing dense roots stay unchanged.
Acceptance adds dense-source-root assertions and source vs restored initialized
result101, Fast/Safe, real source/artifact/AOT and independent relink gates.
