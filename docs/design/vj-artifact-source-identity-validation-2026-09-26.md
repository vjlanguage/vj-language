# VJ Artifact Source Identity Validation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Design and implementation checkpoint. A same-size, same-mtime source edit was reproduced on the ordinary `vj run` path: the selector admitted a linked startup image and executed the old program without entering the source frontend. This is a correctness defect in artifact admission and blocks startup performance claims until fixed.

**Implementation:** The prepared-image and linked-image selectors now validate every canonical graph source from current bytes, verify the entry digest as a member of that graph, and recompute the graph digest before admission. The duplicate stat-authorized source and graph helpers were removed. Linked bytecode source fingerprints are now checked unconditionally; `VJ_LINKED_ARTIFACT_STRICT_SOURCE_CHECK` no longer weakens default admission. The focused selector test covers preserved-metadata entry and dependency edits. Current benchmark evidence and its limitations are recorded in [`vj-artifact-source-identity-2026-09-26`](../research/evidence/vj-artifact-source-identity-2026-09-26/README.md).

## Observed Root Cause

Startup image manifests record SHA-256 identities for the entry source and every source in the executable graph. The ordinary selector nevertheless treated matching file size and modification time as proof that the recorded content hash was current. A caller can preserve both metadata fields while changing bytes; the selector then accepted a stale image. The reproduced app printed `VERSIONAA`, was edited in place to print the same-length `VERSIONBB`, and had its original modification time restored. The next ordinary invocation still printed `VERSIONAA` and did not compile the new source.

This invalidates the assumption that stored fingerprints authenticate current source contents. It also means image selection could violate source semantics, independently of any performance concern.

## Required Contract

- SHA-256 of current bytes is the content identity for every source named by a startup artifact manifest.
- The entry fingerprint and complete graph fingerprint must both be validated from those current bytes before an artifact can execute.
- Size and modification time are advisory metadata only. They may help explain rejection or organize diagnostics, but they cannot authorize a hit or skip content validation.
- Missing, unreadable, malformed, non-canonical, or mismatched source records fail closed to source compilation.
- Hash each canonical source path at most once per selector attempt, then use those verified per-source digests to validate both entry identity and the aggregate graph digest.
- Apply the same default content-identity rule to prepared images, linked images, and linked bytecode artifacts. No environment switch may weaken the ordinary selector's correctness contract.
- A valid unchanged artifact must still be selected before source parsing and semantic analysis. A mismatch must return to the normal compiler path; there is no stale-artifact fallback.

## Implementation Shape

Centralize source validation in the artifact selector. For startup images, compute current SHA-256 values while validating the manifest's canonical graph records; require the entry record to match the entry fingerprint and recompute the aggregate graph digest from the validated path/digest pairs. Remove the stat-success shortcut as an admission path. Avoid hashing the entry twice when it is also a graph member.

For linked bytecode manifests, use SHA-256 content fingerprints unconditionally and remove the `VJ_LINKED_ARTIFACT_STRICT_SOURCE_CHECK` behavioral gate. The application artifact manifest is versioned to v3; v2 manifests fail closed and are rebuilt from source. Preserve existing compiler, ABI, metadata-closure, image-container, and executable-body checks. Stat fields can remain serialized for format compatibility, but cannot authorize a hit.

The existing run-cache and image selectors are distinct products. This change must not weaken their format validation or merge their invalidation rules; it only ensures that source bytes, rather than preserved filesystem metadata, authorize execution.

## Required Regression Evidence

1. Build an ordinary linked image from an entry program, change the entry bytes without changing file size, restore the original mtime, then run ordinary `vj run`. The new output must be observed and the frontend must run.
2. Repeat with an imported dependency while keeping the entry unchanged. The artifact must be rejected and current dependency behavior must be observed.
3. Run an unchanged source graph twice. The second invocation must select the validated image before the frontend and execute successfully.
4. Cover prepared image and linked bytecode admission with preserved-metadata content changes where those products are selected by supported ordinary paths.
5. Re-run the real VJBlog-versus-Node benchmark with the ordinary selector, equivalent response/database semantics, readiness, first request, steady-state throughput/latency, and graceful shutdown. Report cold source and warm artifact separately. Hash-validation cost is part of the ordinary warm-start result.

No speedup is claimed by this design. Correct source identity is a prerequisite; any subsequent performance decision must use profiles and reproducible product benchmarks.

## Serialized Format Compatibility

### Compiler and runtime implementation identity

A September 26 semantic fix exposed a second admission defect. A previously
published linked image for `print("value=" + 1)` still executed after a new
compiler rejected that same source on a cold path. The launcher and compiler
derived their shared identity only from the release version, manually bumped
cache ABI, profile, and serialized format versions. Those fields did not
change when the compiler's variadic argument validation changed. Therefore
the ordinary selector treated old executable semantics as current.

The implementation identity must bind the exact compiler and runtime binaries
that produce and execute the artifact. Both the launcher and compiler use one
shared SHA-256 calculation over the compiler executable, runtime executable,
and versioned format contract with unambiguous domain separation. Missing or
unreadable binaries fail closed to compilation or startup failure; a manual
ABI bump remains necessary for serialized format changes but is not the sole
invalidator for compiler or runtime code changes. The cost of reading these
binaries belongs in the ordinary warm-start measurement. A future build-id
implementation may replace the scan only if its identity is generated from
the complete code and runtime dependency closure and is validated on both
producer and selector paths.

Acceptance requires rebuilding the compiler without editing the source and
showing that an image published by the old executable is rejected by ordinary
`vj run`, then showing that the new compiler rejects the invalid program.
An unchanged compiler/runtime pair must still select its validated image.
This is a correctness gate, not a startup optimization claim.

The shared implementation now hashes the compiler and runtime executable
contents separately and incorporates their SHA-256 digests into one versioned
identity. The launcher and compiler call the same C++ function. The VJBlog
compiler service queries the current launcher identity instead of taking the
first historical cache manifest's `binaryfp`. A focused selector regression
changes a byte in each copied binary and checks that the identity changes;
it also verifies missing runtime failure. The full artifact-selection check
passes. The preexisting linked image for the invalid variadic expression was
rejected by ordinary `vj run` after rebuilding, and the current compiler
reported the semantic error. An unchanged nominal-type source then selected
its newly validated linked image before source compilation. These checks
prove the examined invalidation paths; they do not establish warm-start
performance parity, and the binary hashing cost must be included in the next
equivalent benchmark.

Source identity alone does not make a startup artifact executable by the current runtime. An older adjacent image was selected after the bytecode metadata format advanced to version 14; the image loader then rejected it with `VJ_STARTUP_IMAGE_BYTECODE_INVALID`. The selector's compiler identity did not include serialized format revisions, so a bytecode schema change could leave an old image in the accepted namespace.

The compiler and launcher now hash the same bytecode, metadata, and startup image format versions into their shared run-artifact identity. A format revision therefore changes the admission identity automatically. The observed recovery path was an ordinary `vj run vjblog/migrate.vj`: it rejected the stale image, compiled current source, and completed migration. The real VJBlog HTTP integration run then reached its `/health` response contract and exposed a separate missing security header. This change has no demonstrated startup speedup; its purpose is to reject incompatible artifacts before loading them.

The focused `check_vj_run_artifact_selection.py` check passed after this change. It exercised ordinary linked-image publication, compiler and source-fingerprint invalidation, linked and prepared selection, cache selection, source fallback, invalid-manifest rejection, and the native control path. This verifies selector behavior; it does not establish a Node-equivalent performance result.

## Research Mechanisms

The design follows content-addressed artifact admission rather than timestamp-authorized reuse. Mature build and runtime systems separate artifact compatibility metadata from source/dependency identity and reject stale executable products when their authenticated inputs differ. VJ already records per-source SHA-256 values and a graph digest, so the root correction is to enforce that contract on the default path rather than add another artifact format or selector lane.

## Linked Image Native Capability Closure

An ordinary source run of `testObjectTypeAnnotationContract.vj` succeeded and published a linked startup image. The next ordinary run selected that image but failed because `_json_static_object_new` was undefined. The image recorded standard-library capabilities `000000000000000f`, which omitted the JSON capability even though the executable bytecode referenced a compiler-generated JSON native binding. The source did not import a JSON module, so deriving executable capabilities only from source imports was incomplete.

The linked-image builder now inspects the actual executable string constants against the VM's registered JSON native binding names. A matching binding adds the JSON capability to the image. The shared run-cache ABI moved from 39 to 40 so previously published images with incomplete capability declarations are rejected. On the focused ordinary product path, the cold source run published an image with capability mask `000000000000008f`, and the warm invocation restored and executed it successfully. A separate cache-disabled selector fixture publishes a compact image without an artifact capability manifest; its warm restore succeeds, but it cannot serve as evidence for the capability mask itself.

This closes the observed missing JSON binding. A string-constant scan is conservative and may declare JSON when an unrelated literal equals a binding name. The durable compiler design should record native binding dependencies explicitly in the executable artifact and derive the image capability closure from those typed references. This correctness repair is not a startup performance claim.
