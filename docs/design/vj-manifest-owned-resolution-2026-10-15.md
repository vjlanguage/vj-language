# Manifest-owned package resolution and identity

Status: resolver/schema owner implemented and scoped checks passed, 2026-10-15.
Artifact identity and logical execution package partition remain unimplemented.
The initial baseline cohort contains the pre-implementation proposal; replacement
source and evidence are in manifest-resolution-replacement-20261014T225422Z.
This is an intermediate migration, not complete package or release acceptance.

## Confirmed owning boundary

Ordinary vj run cannot resolve the explicit local blue dependency in the new
three-manifest VJ fixture. Current package_resolver.cpp searches node_modules,
self names and directory candidates, reads main/vjMain, bypasses exports for
subpaths, and ignores declared dependency paths. module.cpp then searches more
legacy paths after resolution fails. Current artifact source manifests record
source files but not the manifest/resolution inputs that authorize the graph.
PackageTypedProduct currently seals a reachable module collection as one identity;
logical manifest packages also require an explicit execution ownership mapping.

Real negative probes confirm undeclared node_modules code executes a user effect.
A separately declared dependency with exports only dot allows blue/private,
builds a checked package and executes the same forbidden effect from that
artifact. Legacy main is present only to expose the baseline search behavior;
it is not a target schema or compatibility requirement.

A separate ordinary launch probe removes the declared dependency without changing
VJ source bytes. Before and after traces both decode the adjacent artifact, and
both executions print PACKAGE_IDENTITY_READY. This confirms manifest-only binding
changes do not invalidate the current checked artifact. The initial inline audit
expected a nonexistent artifact.load phase; corrected assertions use the recorded
artifact.execution-image-decode and artifact.tables-decode phases. Raw traces and
the audit correction are retained. No performance conclusion follows from this
correctness probe.

## Design comparison and mature implementations

Compare adding a declared-path candidate to the existing search chain, introducing
another selected resolver, and replacing the package path owner. Select one
manifest-owned resolution graph. The first two preserve ambiguous authority and
allow failed policy decisions to fall through to directory candidates.

Cargo uses explicit path dependencies relative to their declaring manifest.
Node package exports delimit public subpaths. Apply those principles to VJ's
accepted manifestVersion1, name/version, entry, exports, workspace and local
path-dependency contract; do not import Node compatibility or Cargo wire formats.
Official sources inspected:
https://doc.rust-lang.org/cargo/reference/specifying-dependencies.html#specifying-path-dependencies
https://nodejs.org/api/packages.html#package-entry-points
The separate Rust resolver.rs is behavioral evidence for manifest checks, not
an alternate backend to invoke from the ordinary product.

## Boundaries and invariants

1. One compiler session admits an immutable package-resolution graph before
   source discovery publishes executable ownership. Use the bundled yyjson
   syntax reader directly; do not retain the ad hoc top-level string scanner
   or borrow runtime JSON values for compiler policy. Validate a bounded full
   JSON object, duplicate keys, manifestVersion1, field shapes and exact names.
2. Find the importing source's owning package using canonical roots and nearest
   manifest boundaries. A workspace-only manifest defines workspace membership,
   not permission to import every member. Standalone source remains an explicit
   source entry; define and test its private relative-import root separately.
3. A public bare import binds to a dependency declared by that owner, or a
   permitted self export. Relative dependency paths are interpreted at their
   declaring manifest, not cwd. Local path admission verifies canonical roots,
   workspace containment where present, reserved std/intrinsic names and exact
   case. Unused dependency declarations confer no ambient source search.
4. Exports is the public subpath map. Dot selects the package entry export;
   other keys require an exact declared public target. No private path fallback,
   extension/directory candidate search, package.json adapter, node_modules
   search, vjMain/main compatibility or alternate resolver selector.
5. Relative imports stay inside their own package and do not cross a nested
   package or toolchain boundary. Absolute entry arguments remain valid;
   absolute import spelling must not bypass package/export ownership.
6. std remains toolchain-owned and host intrinsics retain their existing checked
   owner capability. A dependency alias cannot shadow those namespaces.
7. Failed or ambiguous resolution is terminal before main, initializers or other
   user-visible effects. All statically imported bodies, including uncalled
   bodies, are checked before executable publication.
8. Manifest name/version/root, exports, declared bindings, canonical resolved
   targets and all inputs that influence ownership participate in compilation
   identity and adjacent-artifact invalidation. Record absent ancestor manifests
   and symlink/binding changes where they can change owner selection. Source
   hashes alone are insufficient. A manifest-only edit must invalidate reuse.
9. Logical packages receive authenticated package/symbol identities. Do not
   count a multi-manifest source graph as a multi-package execution closure if
   its functions are still merged into one app owner. Package units may project
   one canonical checked body catalog; no duplicate runtime or AST authority.
10. The same graph, bindings and ownership feed source, checked artifacts, native
    promotion/fallback and optional AOT. std and application dependency binding
    must eventually retire module-stem/plain-name guessing in cpp_product_compile.

## Lifetimes, concurrency and failures

The compiler session owns immutable admitted manifests, canonical roots and
resolution inputs; graph and source-generation capabilities retain it until
all dependent checked artifacts or body jobs have settled. Parse into private
staging, then commit the graph. Source/body/capture/type facts remain governed
by the existing generation publication model. No cache stores failed lookup or
mutable filesystem authority. Concurrent users share admitted immutable data;
mutation during compilation is detected before effects/artifact publication.
Allocation, malformed JSON, missing inputs, escaping symlinks, wrong manifest
versions, undeclared dependencies, private exports and changed bindings all
fail at the resolution/identity owner. No search fallback repairs a rejected
capability. A retry starts a fresh compiler session after input repair.

## Migration and acceptance

- Replace package_manifest and package_resolver policy at the actual ordinary
  module discovery entry. Remove its legacy fallback chains; preserve std and
  private-relative behavior through the single checked contract.
- Include resolution inputs in package identity and adjacent-artifact validation
  in the same change; do not ship a manifest-aware cache that ignores those
  inputs. Do not restore old decoders/selectors to mask invalidation.
- Establish the manifest-to-package-unit function mapping. Inspect strict VJLK4
  metadata and real output identities before claiming a three-owner closure.
- Active positive checks: declared local paths, exact public subpath and self
  import, relative private helpers, separate same-signature providers returning
  different values, dependency order and source/artifact/AOT parity.
- Active negative checks: missing/undeclared dependency, private subpath, reserved
  namespace shadow, cross-package relative/absolute escape, symlink escape,
  invalid/duplicate/oversized JSON, wrong versions, duplicate package identities,
  missing entry/export targets and uncalled invalid imported bodies. Every
  rejection must occur without the user-effect marker.
- Invalidation checks: dependency source edit, exports-only/dependency-only edit,
  manifest name/version change, newly created nearest manifest and symlink
  target change. Explicit authenticated artifacts retain immutable behavior;
  ordinary source reuse must reject stale resolution inputs.
- Product/GC Fast/Safe, scoped C++ review, new resolver-owned tests, ordinary
  compiler/middleware/invalidation/Blog GA and fresh representative acquisition.
  Recheck Blog/capture/worker only after runtime changes, not for diagnostic
  fixture additions. Node comparisons remain prohibited until the complete gate.

Core placement benefits backend/automation modularity and agent repair through
explicit provenance and failure classification. Complexity is an owned compiler
resolution/identity graph, not another execution backend. Quantitative performance
benefit is unknown. Registry/distribution and complete package/tier lifecycle
acceptance remain separate unfinished scope; no historical queue is reactivated.

## Implemented boundary and remaining migration

The ad hoc manifest string scanner, main/vjMain/package.json selection, implicit
package entry and node_modules/search-path candidate chain are removed from the
source resolver. One bounded strict yyjson schema reader publishes owned compiler
values transactionally. The session retains immutable successful manifests and a
fixed standalone root. Failed policy decisions no longer fall through the loader
to raw filesystem keys. Private import authority requires both canonical importer
and target containment, with nested package and dangling manifest boundaries.

Final producer source, checked artifact and optional AOT all pass the new real
three-manifest function-reference fixture with distinct same-shaped results.
Ordinary public import passes while undeclared, unexported, absolute and existing
cross-package private imports fail without effects. A valid entry control passes;
the same program with malformed/dangling manifests fails before its main effect.
800 concurrent resolutions and schema/lifetime tests pass; this is not exhaustive
race or allocation-failure acceptance. Source-graph configuration fields that no
longer grant authority remain API migration debt. Other historical path tests are
not the new package contract.

A fresh final-producer artifact still executes after its dependency declaration
is removed. Artifact inputs must now migrate to the same resolution authority,
including manifests, binding identities, canonical symlink mappings and absent
boundaries. Do not ship source-only enforcement as complete package permission
acceptance. Logical manifest partitions still need runtime owner mapping. The
complete correctness gate is failed; performance and all Node ratios are unknown.
