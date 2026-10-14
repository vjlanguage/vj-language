# Package Identity and Import Resolution Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-27
Status: Selected; manifest schema v1 and Rust resolver implemented; VJBlog and `vj-express` manifests now use the selected workspace/local-dependency/export model. The 2026-09-28 ordinary `vj run vjblog/api.vj` probe resolves the declared package graph, then stops on eight absent replacement `std.*` modules before whole-graph type checking. A process-level integration test imports VJBlog's public taxonomy module through its package self-reference export and exercises its HTTP/SQLite handlers. The earlier 86-source-module, 465-unresolved-name diagnostic came from an overlay with an empty prelude; it is historical and does not describe the current CLI result.
Scope: Static source imports for one ordinary `vj run app.vj` invocation

## Decision

VJ source imports resolve through explicit package identities and declared package boundaries. A package is a directory tree rooted at a VJ package manifest. Each manifest gives the package's stable name, version, entry module, and public export map. A workspace manifest declares its member packages and local path dependencies. The lockfile, when external dependencies are introduced, pins exact package content and integrity; running an application never fetches or updates dependencies.

The source import forms are:

- `./name` and `../name` for private modules within the importing package. Resolution must remain inside that package root after canonicalization.
- `packageName` for a dependency's declared entry export.
- `packageName/subpath` for an explicitly exported public subpath. Undeclared package internals are inaccessible through package imports.
- `std.name` for a toolchain-owned standard-library module. `std` is reserved and cannot be shadowed by a user package.

Package names are exact, case-sensitive identifiers. Each specifier has one interpretation; dotted standard-library names are not also filesystem aliases. Source extensions are omitted from VJ module specifiers and selected by the language toolchain. Filesystem paths are never import identities. Existing VJBlog and standard-library source imports using `std/path` were migrated to the canonical `std.path` form; 82 imports across 33 files changed. The legacy resolver already maps dotted standard-library identities to source paths, so this spelling migration remains compatible with the current product while removing the alternate form from the replacement source graph.

The package resolver consumes an immutable workspace/package description created before graph loading. It produces a canonical source identity or a deterministic resolution diagnostic. Module graph deduplication uses that identity. The resolver does not search ambient directories, current working directory aliases, environment-dependent paths, or network registries.

`PackageResolver::from_workspace` is the construction boundary for that description. It validates and canonicalizes package roots, exports, and dependency edges before publishing the resolver. The filesystem manifest loader converts schema-v1 manifests to the same package definitions and delegates to that constructor, so resolution invariants have one owner.

## Manifest model

The greenfield manifest format is `vj.json`. Schema version 1 is implemented by the replacement resolver and contains:

- `manifestVersion`: required schema version;
- `name` and `version`: required package identity;
- `entry`: required path relative to the package root;
- `exports`: explicit mapping from public specifiers to source modules;
- `dependencies`: named package references, initially local workspace paths;
- workspace membership in a root manifest. A workspace-only root manifest contains `manifestVersion` and `workspace.members`; package manifests contain the package fields above. The repository root declares `vjblog` and `stdlib/express` as members, and VJBlog declares Express as a local dependency with explicit exports.

The supported dependency form is a named local workspace path, for example `"dependencies": {"vj-express": {"path": "../express"}}`. The workspace member path and dependency path are resolved relative to the manifest that declares them, canonicalized, and required to remain within the workspace root. Remote versions, integrity fields, and lockfiles are not accepted by this schema yet.

Every package must explicitly export its entry using the `"."` key, with the target equal to its `entry` path. Additional public subpaths use keys such as `"./request"`; their values are package-relative source paths. Package paths never rely on ambient search directories.

Paths in manifests are relative, normalized, and validated against their owning root. Duplicate names, undeclared dependencies, missing exports, cycles with disallowed initialization behavior, and path escapes are deterministic errors. This decision does not yet select remote registry protocol, version-range syntax, or lockfile encoding. Those must be specified before remote packages are accepted.

Existing `vj.json`, `package.json`, `main`, and `dependencies` files in the repository are migration evidence, not automatically valid greenfield manifests. There will be one canonical manifest contract; no permanent dual-manifest fallback.

Example workspace root:

```json
{
  "manifestVersion": 1,
  "workspace": {"members": ["app", "stdlib/express"]}
}
```

Example package manifest:

```json
{
  "manifestVersion": 1,
  "name": "app",
  "version": "1.0.0",
  "entry": "main",
  "exports": {".": "main", "./config": "src/config"},
  "dependencies": {"vj-express": {"path": "../stdlib/express"}}
}
```

## Evidence and design transfer

- Go uses a module path as the stable import prefix and joins it with package subdirectories. This offers one unambiguous identity namespace. VJ adopts stable package identities, but chooses explicit exports rather than making every subdirectory public. See [Go module reference](https://go.dev/doc/modules/gomod-ref).
- Node recommends package `exports` for new packages; when present, it defines the allowed entry points and encapsulates unexported subpaths. This gives package authors control over public API and permits internal refactoring. VJ adopts explicit export maps, while excluding Node's conditional exports and runtime filesystem lookup from the initial contract. See [Node package documentation](https://nodejs.org/api/packages.html).
- Cargo's manifest separates package identity and declared dependencies from source imports, while Cargo.lock records a resolved dependency graph for applications. VJ follows the separation and reproducibility principle, without selecting Cargo's registry or version policy for VJ packages. See [Cargo manifest reference](https://doc.rust-lang.org/cargo/reference/manifest.html) and [Cargo lockfile reference](https://doc.rust-lang.org/cargo/guide/cargo-toml-vs-cargo-lock.html).

The transfer is deliberately small: stable identities, declared dependencies, explicit public boundaries, and reproducible resolution. It avoids inheriting Node's multi-mode compatibility rules, Go's repository-shaped module paths, or Cargo's registry assumptions without evidence.

## Ownership and resolution invariants

- Workspace discovery happens once from the entry package; no ambient package search occurs.
- Workspace package manifests are parsed into the immutable package table during resolver construction. Import-edge resolution reuses that table and never rereads manifests.
- The immutable package table owns package identities, roots, exports, entries, and dependency edges for the compilation session.
- Relative imports are private to the importing package and cannot cross its canonical root.
- Package imports must name a declared dependency (or the package's own exported name) and a declared export.
- Standard-library modules are toolchain declarations, not source-path mount aliases. Their declarations participate in complete static checking before execution.
- Canonicalization and root-containment checks happen once when resolving a specifier. The graph consumes the canonical identity without repeating path normalization.
- The same package/module reached by multiple specifiers maps to one module identity; conflicting mappings are errors rather than search-order choices.
- Resolution is deterministic and independent of process working directory, directory enumeration order, and machine-specific global installations.

## Migration

1. Extend the versioned manifest/workspace schema only when package distribution evidence requires it.
2. Inventory actual VJBlog and standard-library package surfaces, then map imports to relative, exported package, or `std` imports.
3. Integrate immutable manifest loading and package resolution with source loading, then migrate representative packages and prove their complete graph. VJBlog and Express manifest migration is complete; standard-library/runtime service migration is not.
4. Build the full static graph and type-check all modules before any initializer or entry execution.
5. Route the ordinary product command to the replacement only after semantics, diagnostics, and package boundary tests pass.
6. Delete old alias resolution and dual-manifest behavior once the replacement owns product imports.

## Acceptance

- Relative imports cannot escape their package, including through symlinks.
- Undeclared dependencies and unexported subpaths fail before execution.
- Package self-reference is permitted only through declared exports.
- Standard-library imports cannot be shadowed by workspace packages.
- Equivalent paths/specifiers resolve to one canonical module and parse once.
- Resolution results and diagnostics are stable across working directories and filesystem enumeration orders.
- A lockfile fixture reproduces exact dependency identities without network access.
- Ordinary `vj run app.vj` performs complete validation before side effects.
- Startup and runtime performance are measured only after the full product path and equivalent Node workload exist; no resolver-only microbenchmark can establish the performance goal.

## Open decisions

- Exact JSON schema, validation diagnostics, and lockfile format.
- Whether a package export names one source file or a module namespace.
- How a workspace root and entry package are discovered without ambient working-directory behavior.
- Host-interface module nodes and the restricted standard-library intrinsic import boundary; see [the prelude and host intrinsic boundary](vj-prelude-and-host-intrinsic-boundary-2026-09-28.md).
- Remote registry, version constraints, integrity hashes, and offline installation behavior.
- Package initialization ordering and cycle semantics.
