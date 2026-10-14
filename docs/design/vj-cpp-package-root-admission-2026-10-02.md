# Compilation-Session Package Root Admission

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented; sampled five-strategy acceptance recorded below. Full acceptance remains incomplete.

## Measured reason

The accepted product's first package resolution recorded 19 successful self-package
imports. Exact-case checks attempted 152 directory opens and examined 2,253 entries,
taking 2.941-3.186 ms inside 3.264-3.721 ms total package resolution. Reordering
existence checks did not establish any improvement and was withdrawn. This candidate
changes the owner of root admission, not the order of those predicates.

## Ownership and data flow

A compilation loader's resolution owner holds a PackageResolutionSession. Its
read-only views share that owner. No process-global or persistent state exists.
An admitted root binds its exact supplied spelling to a canonical directory.
Admission verifies all supplied components and directory type, then publishes
only successful roots. Failed roots remain retryable. The owner is synchronized;
lookup returns an owned string, never a borrowed map reference. Destruction of the
last owning loader/view releases the root identities. Independent loaders admit
independently. Standalone resolution creates an ephemeral session and uses the
same algorithm.

Package selection, manifest precedence, nearest dependency selection and source
entry selection retain their current rules. Once selected, a source entry consumes
its admitted root and verifies the package-relative suffix rather than re-enumerating
absolute ancestors. Source file type, exact suffix spelling, parent traversal
rejection and output-buffer bounds remain mandatory. Paths returned by the public
resolver keep their supplied spelling; the existing module identity owner performs
canonical source publication. This component does not replace package discovery or
manifest parsing and does not claim a complete manifest-based package graph.

## Invariants and failure modes

- No missing root, wrong-case root, non-directory root or canonicalization failure
  is published. Wrong-case child files and directories remain rejected.
- Symlink root spellings are validated before canonicalization; suffix checking
  follows the canonical root. Stable-filesystem resolution retains current symlink
  behavior, including child links. Symlink containment rules are not introduced.
- No module source, checked body, failed lookup or cross-session admission is reused.
  Complete checking of uncalled imported bodies remains before effects.
- Resolver inputs and filesystem topology must remain stable during a compilation
  session. Neither the current resolver nor this candidate provides an atomic
  snapshot against concurrent renames or symlink retargeting. Admission is not a
  security boundary against filesystem mutation. A source-snapshot redesign is
  separate required work before making such guarantees.
- Allocation failure follows the compiler's existing container allocation policy;
  this change does not establish recoverable OOM behavior.

## Migration and acceptance

The owning loader passes its session through the existing resolution function.
Root admission and suffix validation replace full-path checks in the package
producer. No legacy full-path fallback is added after failed admission.

Required checks: valid and missing entries, exact and wrong-case root/child paths,
symlink roots and children, directory candidates, parent traversal, buffer overflow,
independent sessions, nearest-package shadowing, scoped packages, manifests and
uncalled-body errors. Then run ordinary equivalent retained-product comparisons
and all five flags. Publish absolute readiness, first-response coverage, throughput,
p95, CPU and memory with intervals. No gain estimate is inferred from diagnostic
intervals. Keep or withdraw based on verified correctness and measured behavior.

## Mature implementation comparison

[Node's CommonJS loader](https://github.com/nodejs/node/blob/main/lib/internal/modules/cjs/loader.js)
uses candidate stat checks and module/path identity tables. VJ's stricter exact-case
rule is retained. The borrowed principle is session-owned identity and checking
only the unresolved suffix; this is not a claim of identical semantics or performance.

[Five-strategy measurements, controlled tradeoffs and remaining acceptance](vj-cpp-package-root-owner-five-result-2026-10-02.md).
