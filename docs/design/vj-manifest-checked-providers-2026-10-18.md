# Manifest-owned checked dependency providers

Status: design recorded before implementation. Full replacement acceptance is
unproven. This addresses the existing dependency-export-identity blocker.

## Evidence and compared designs

The v17 unit-artifact cohort passes54 package cases but ordinary entry hydration
accepts only one application pack plus the standard pack. Manifests resolve source
exports without checked-provider declarations. A second independent user provider
cannot reach the shared unit linker through ordinary imports. This is an admission
architecture gap, not an execution-tier performance diagnosis.

The existing semantic pack also represents user paths relative to the producing
project or legacy search roots. Dependencies outside that project need an explicit
relocatable declared-dependency identity, not another path search fallback.

Cargo's [dependency declarations](https://doc.rust-lang.org/cargo/reference/specifying-dependencies.html)
separate dependency identity/location from source imports. Go's
[module graph](https://go.dev/ref/mod#module-graph) makes selected dependency edges
explicit. VJ retains its existing exact path manifests and checked-unit equality;
it does not add registries, version selection or a second runtime here.

Compared: additional environment pack slots are rejected as another product owner;
one merged application artifact cannot prove independent ownership; blind adjacent
file discovery has no declared package authority. Selected: manifest-owned paired
artifacts admitted on actual static-import discovery, through the existing semantic
loader and common complete-unit linker.

## Contract and boundaries

A package may declare `"checked":{"interface":"provider.vjsi","program":"provider.vjp"}`.
Both paths are nonempty relative package-contained paths with the indicated suffix.
Unknown/duplicate fields, parents, absolute paths and symlink escapes reject. A
workspace-only manifest cannot declare a provider. The field is part of the exact
manifest bytes and therefore invalidates earlier semantic witnesses when changed.

The source entry's own package is compiled from source; its declared output pair
specifies the package products and never replaces the source being built. On a
static import into another package, the compiler session reads the already admitted
nearest manifest, authenticates its declared interface/program pair, and requires
the requested module to have an executable owner. Missing/stale declared products
fail before execution rather than silently falling back. No declaration means the
existing ordinary source dependency path. Unused dependencies are not admitted.

Interface writing uses the same manifest-declared program when writing its paired
interface. Existing explicit application tooling remains a migration boundary until
its replacement passes required checks; no additional environment selector or
compatibility adapter is added. Its eventual retirement remains required by the
original goal, and this change alone does not accept that goal.

User module transport gains a declared dependency-chain identity. Aliases are
hex-encoded and separated by dots; the first slash separates that chain from the
private package-relative file path. Example `dependency/636f6d6d6f6e/state.vj` names
alias `common`. Chains are traversed through each package's declared path binding,
never display names, search roots or filesystem guesses. A deterministic bounded
breadth-first walk selects a producer chain when several aliases reach the same
root. Resolution authenticates each manifest and rejects traversal/ambiguous path
syntax. The existing reserved standard namespace remains separately owned.

Semantic-pack version17 replaces the old user-dependency transport; old formats
reject. A provider is decoded relative to its admitted package root using a local
loader configuration view sharing the current arena/cache, never by mutating the
live loader configuration. Exact declared program association overrides no other
provider and cannot be redirected by standard-library environment settings.

## Invariants, lifetime and failure

- All package discovery/admission happens before initializers, main or host effects.
- One compiler session owns the configuration fingerprint, admitted provider roots,
  type context and cache. This state is private to discovery; no concurrent loader
  mutation or runtime access is introduced. Read-only execution workers see only
  the sealed checked program.
- The requested canonical module must belong to its nearest admitted manifest.
  The source entry package never loads its own declared output as an input.
- Each distinct provider's complete unit catalog reaches the existing linker.
  Equal shared units select once; differing data, initializers, references or
  generation reject. No function-level deduplication or larger-image selection.
- Repeated semantic module owners must agree on checked source/context/manifest
  and interface witnesses before reuse. A later pack cannot silently replace an
  already discovered module. Runtime catalog equality remains independently checked.
- Pack validation stages modules before cache publication. Failure invalidates the
  complete compiler transaction; a failed session cannot retry its mutated arena.
  No partially admitted program or user-visible effect escapes.
- Canonical paths and strings are owned for every decode call; pointers borrowed
  from a temporary path/configuration are not retained by published modules.
- Per-provider file association, producer fingerprint and source/manifest witnesses
  remain mandatory. A checksum alone does not establish semantic authority.
- Cancellation, scheduler, GC, host effects, tier promotion and shutdown remain the
  existing shared runtime contract. No new evaluator or runtime tier is introduced.

## Migration and acceptance

1. Add strict manifest parsing and failing ordinary diamond acquisition first.
2. Add declared-dependency module transport and on-demand compiler admission.
3. Build A and B independently, each importing mutable package C outside its
   project root. Consumer imports both through declared public exports, with no
   application/standard selector repurposing. Require one C initializer and exact
   interleaved41/42/43/44 state through source/program/AOT; retain traces proving
   distinct provider admission.
4. Reject missing/corrupt/foreign program associations, stale C source/manifest,
   interface/program path escapes and conflicting shared generations before output.
   Test an unused declared missing provider without eager failure.
5. Qualify producer artifacts, compiler/package controls, Fast/Safe, ordinary
   applications, cancellation and actual promotion; authenticate exact current
   identities. Retain every unsuccessful acquisition. No Node comparison before
   full replacement correctness. Performance improvements remain unknown.

Backend/automation benefit: independently built packages compose one shared state
and lifecycle owner using ordinary commands. Agent benefit: explicit manifest paths
and diagnostics replace hidden environment composition. Placement is compiler-owned
package admission and artifact transport, not language syntax or platform policy.
Complexity cost is a bounded dependency identity walk, paired-product validation and
one per-session admission registry. Research is not counted as delivered progress
until the implemented boundary and representative acceptance pass.
