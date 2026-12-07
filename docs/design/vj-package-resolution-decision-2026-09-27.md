# Package Identity and Import Resolution

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-06 -->

This record summarizes the replacement Rust frontend resolver. The C++
launcher has a separate module and package resolution path.

## Manifest and graph

The resolver loads `vj.json` schema version 1 from the entry package and its
workspace. A workspace lists member paths; each package declares its name,
version, entry, export map, and local path dependencies. The entry must be
exported as `.`. Package roots, dependencies, entries, and export targets are
canonicalized and checked against their workspace/package roots before the
resolver graph is published.

Resolution supports relative imports within the importing package, the
package's own exported subpaths, explicitly declared workspace dependencies,
`std.*` modules under the toolchain root, and registered `intrinsic.*` host
modules imported by standard-library sources. The `std` name is reserved.
Package imports cannot reach private exports, undeclared dependencies, or
toolchain sources through application paths. See
[`resolver.rs`](../../engine/rust/src/resolver.rs) and
[`module_graph.rs`](../../engine/rust/src/module_graph.rs).

## Maintained coverage

Resolver tests cover workspace-only roots, local dependencies and exports,
explicit graph construction, package/dependency path escape rejection,
undeclared dependencies, private exports, reserved standard-library imports,
host intrinsic boundaries, and preventing application imports from reaching
toolchain sources. The ordinary replacement driver constructs the resolver
before loading the compilation session; see
[`driver.rs`](../../engine/rust/src/driver.rs).

The resolver does not implement remote dependencies, version selection,
lockfiles, or network installation. These are unsupported inputs, not pending
requirements for the current schema. This record makes no claim about the
separate C++ resolver or complete application migration.
