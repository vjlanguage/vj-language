# Package Resolution Directory Snapshots

## Root cause

The ARM64 source-cold Blog API trace attributes 14.5 ms to canonical import
resolution across one startup. `module_resolve_path` reaches the package
resolver for each discovered edge. `canonical_path` checks exact path casing
by opening a `directory_iterator` for every component, so shared parent
directories are enumerated repeatedly during one immutable package session.
The existing module-resolution cache is keyed by importer and specifier and
does not remove this work for distinct import edges.

## Design

Cache successful directory-entry snapshots inside the existing
`VjPackageResolutionSession`. This cache accelerates only exact-case component
checks. Every complete candidate still passes `std::filesystem::canonical`,
file-kind validation, package-manifest ownership, dependency/export checks,
and the existing package-boundary checks.

The cache is bounded to 256 directories and 32,768 entry names per resolution
session. When either bound is reached, new directories use the uncached path.
Directory enumeration errors are never cached. A component miss refreshes the
directory snapshot, preserving retry behavior when a previously missing file
appears. A fresh package compilation receives a fresh cache. Manifest absence
is not cached: a newly appearing manifest must become the nearest ownership
boundary immediately, including during a failed-resolution retry in the same
session.

## Invariants and failure handling

- Exact spelling remains mandatory on every path component.
- Canonical-path resolution and symlink resolution remain mandatory.
- A failed or incomplete directory iteration is not cached.
- Cache allocation/budget inability cannot grant an import; it falls back to
  the existing exact-case directory scan.
- Cached names are metadata only; the cache does not retain source contents,
  manifest authority, parsed modules, or executable artifacts.
- A fresh package generation creates a fresh session and therefore observes
  current filesystem state; within a session, negative path and manifest
  findings are refreshed rather than trusted as authorization.
- A hit is read under a dedicated mutex; directory I/O occurs outside it.
  Concurrent first lookups may enumerate the same directory, then publish an
  equivalent immutable snapshot.

## Mature implementation reference

The C++ filesystem contract treats `directory_iterator` as an input iterator
and leaves the order of entries unspecified. The implementation therefore
uses a session-owned name set, never traversal order, and retains canonical
path checks as the authority. Go's `filepath` package similarly distinguishes
path evaluation from directory walking; this change memoizes only the
generation-local exact-name lookup and does not replace canonical resolution.

References: [C++ filesystem directory iterator draft](https://isocpp.org/files/papers/N4944.pdf),
[Go filepath package](https://go.dev/pkg/path/filepath/).

## Acceptance

Run the package-resolution session tests, then the guarded ARM64 ReleaseFast
build and same-source Blog API source-cold workload. Correctness must preserve
exact-case rejection, symlink/package-boundary rejection, retry after a failed
missing-root lookup, stable resolution inputs, full response/effect checks, and
clean shutdown. Compare readiness and phase attribution against the existing
five-round producer-bound baseline. Do not run a Node comparison or attribute a
performance improvement unless the matched confidence interval excludes no
change.
