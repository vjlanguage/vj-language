# Resolution-owned checked artifact input identity

Status: implemented and scoped ordinary-launch regression gate passed, 2026-10-15.
The pre-implementation version is preserved in the evidence cohort.

## Baseline and decision

Fresh ordinary adjacent-artifact reuse still runs after a declared dependency is
removed. The source-only v3 sidecar omits the compiler session that authorized
imports. Do not add an ancestor-manifest scanner as an independent second owner.
Expose successful resolution edges and immutable admitted manifest snapshots from
the existing session, serialize them in a single v4 checked-input sidecar, and
replay them with that same resolver in a fresh session before artifact admission.
Old sidecar formats fail closed into ordinary source compilation, with no adapter.

Cargo fingerprints dependency inputs, not just the root source:
https://doc.rust-lang.org/stable/nightly-rustc/cargo/compiler/fingerprint/index.html
VJ applies dependency identity tracking to its own package permission graph.
Research only counts when this design is implemented and verified.

## Invariants, lifetimes and failure

The generation owns immutable manifest bytes and canonical manifest input paths.
Successful resolution records retain original request/importer and canonical target;
failed resolutions never publish an edge. Shared session snapshots are copied under
its mutex. No runtime values or source ASTs enter this input proof. Input stability
is checked at publication: current manifest bytes must match admitted bytes.
A fresh verifier admits the entry first, then replays recorded requests under the
same project root and compares exact canonical targets and admitted manifest set.
This detects changed binding paths, export authorization, symlinks and inserted or
removed nearest/workspace boundaries. All source and manifest content digests are
validated separately. Changed input means normal source compilation or its diagnostic,
never execution of an unauthorized cached program. No side effects occur in replay.
Concurrent external filesystem mutation is outside the stable-generation contract;
publication/replay mismatches fail closed. Sidecar paths use reversible hex encoding
for resolution fields; malformed/duplicate/missing records reject. Do not claim the
sidecar is a cryptographic signature or remote trust boundary.

Publication writes one temporary file and renames after complete validation. Scope
is source launch artifact freshness. Explicit self-contained program execution and
portable authenticated provenance need separate contracts; no fallback tier changes.
Logical runtime package partition and broader semantic/lifecycle gates stay open.

## Acceptance

Ordinary unchanged adjacent artifact reuse must decode; manifest-only dependency,
exports, package version/name and nested boundary changes must reject reuse.
Dependency/export symlink retargets must reject stale bindings. Restore original
inputs and reuse must recover. Source/artifact/AOT multi-manifest function values,
compiler owner checks, product Fast/Safe and current source capture/reference checks
must pass. Exact output/effect/trace assertions distinguish source fallback from
cached execution. Malformed sidecar formats fail closed. No new Node comparisons.

## Verified scope

Evidence: docs/plan/evidence/resolution-artifact-identity-20261014T230516Z/.
The v4 sidecar carries successful edges, immutable manifest input identities and
source/manifest fingerprints from one session. Publication compares admitted bytes
before serializing. Ordinary launch replays the graph with the same resolver and
requires exactly the admitted canonical manifest set. Old v2/v3 formats have no
compatibility adapter. Actual artifact content is paired to these inputs using its
canonical digest independently of size/mtime; artifact admission retains its normal
integrity validation. A 16MiB acquisition bound, fixed line buffer, record bounds,
strict integer/hex fields and explicit duplicate-count rejection bound malformed
input handling. This currently reads/hashes the artifact for pairing and again for
normal admission; its cost is unmeasured and not an optimization claim.

The final oracle covers dependency/exports/version/name/schema mutation, inserted
nested boundary, declared-dependency and public-export symlink retarget, malformed
sidecar fields and old formats, valid same-size/time artifact replacement, and
restored-input reuse. Source fallback and artifact decode are distinguished with
trace and exact output assertions. The reviewed acquisition retains timeout output
and terminates its process group; the independent partial-output probe passed.
Source/artifact/AOT function-reference fixture, source capture/reference, compiler
owner, ordinary source mutation invalidation and product Fast/Safe pass. Repetitions
and these checks do not establish portable race/OOM or complete language acceptance.
Manifest versions still need integration into logical execution package identities;
three source manifests are not proof of three runtime package owners. Full Blog,
Express, lifecycle and independent metric acceptance remain open. All Node ratios
and scored metrics remain unknown. No new Node comparison was performed.
