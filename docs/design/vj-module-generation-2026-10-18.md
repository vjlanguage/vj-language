# Module generations before independent package namespaces

Status: preimplementation decision, 2026-10-18. B2 remains open. The preceding
ordinary construction cohort is the baseline, not acceptance of this change.

## Root and design comparison

The current package digest includes the entire incoming application closure.
Declaration keys include only their own module path/source/kind/offset. Removing
that closure digest alone would lose transitive dependency invalidation. Module
subsets also vary by importer; checking all unimported exports would violate the
selected transitive static-import validation boundary.

Separate package namespace, checked module generation, and construction unit
membership. Rust's [StableCrateId](https://doc.rust-lang.org/beta/nightly-rustc/rustc_span/def_id/struct.StableCrateId.html)
separates persistent naming from session indices and rejects collisions. LLVM's
[ORC design](https://llvm.org/docs/ORCv2.html) separates symbol namespaces and
materialization/resource ownership. VJ must retain exact immutable data owners;
renaming hashes without generation conflict admission is insufficient.

Use the existing checked-context algorithm rather than a second source/dependency
hasher. It binds canonical owner, retained source, nearest admitted manifest, and
outgoing transitive checked edges. Incoming importers and unrelated modules do not
participate. Share one private memo across the complete sealing batch instead of
recursively hashing each root separately. Keep the whole-closure acquisition digest
and current package generation unchanged until conflicting module generations can
be rejected across complete storage units and the root linked catalog.

## Boundaries and invariants

- The semantic package sealer owns immutable per-module checked-context records.
  Declaration version2 binds that context, canonical path, kind, and source offset.
- Only the admitted static graph is visited. No directory scan, extra semantic
  checks, executable selector, evaluator, or benchmark path is introduced.
- The batch helper is one call-local DAG traversal. Cached authenticated pack
  contexts must be canonical lowercase SHA256 hex. Cycles, absent source/authority,
  malformed cached contexts, and incomplete edges fail before publication/effects.
- Outputs and module back-links publish only after every allocation and generation
  succeeds. Failure preserves the caller's previous batch output and an unsealed
  product has no partially published generation/declaration/package catalog.
- Owners, checked edges and source snapshots stay borrowed only for synchronous
  sealing; the published product owns copied strings. No global memo or mutable
  cross-thread cache is added. Concurrent readers consume the sealed product only.
- No runtime, scheduler, GC roots, cancellation or shutdown ownership changes.
  There is no legacy identity fallback. Source/program/AOT use the same sealer.
- Exact producer admission prevents mixing generations with older declaration
  algorithms. The wire layouts are unchanged by this step; no old-format adapter
  is added.

## Migration and acceptance

First batch existing checked-context construction, publish module generations, and
replace own-source-only declaration keys. Verify unchanged modules across entry and
inventory order, fresh equal-source owners, source edits, outgoing dependency edits,
unrelated incoming importers, canonical-path rejection, invalid cached contexts,
cycles and allocation rollback. Compare batch/single results. Run guarded Fast/Safe
product checks and current ordinary package/generic provenance controls. Preserve
all failures and exact producer/input identities; run no Node comparisons.

Then transport canonical module owner/generation through complete units and linked
metadata with strict conflict admission. Only after that, remove incoming closure
and selected module membership from package namespace identity. Complete provider
initialization ownership and portable template authority remain required. The
unchanged full diamond and source/program/AOT shared-state/invalidation matrix must
pass before B2 can close. This enabling step cannot close B2 by itself.

Backend/automation benefit: safe dependency invalidation during independent package
composition. Agent benefit: explicit inspectable module generation and failure
boundary. Placement: compiler semantic construction, not core language syntax,
standard library or platform. Complexity cost is one shared traversal API and one
owned string per module; performance improvement is unknown until measured.
