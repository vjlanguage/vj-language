# Package query architecture proposal

<!-- VJ-DOC-SCOPE: proposed; not implemented; reviewed 2026-12-06 -->

The proposed design separates package compilation into authenticated syntax,
interface, body-check and executable-lowering results, keyed by source,
compiler and target identities. Dependencies invalidate consumers when any key
changes; failed queries do not publish successful results. This is a design
candidate, not current source guidance or a selected implementation.

The current source path uses `PackageCompilationSession` for graph/index and
owner coordination, while module ASTs and semantic analyzers remain loader
owned. See [`source package compilation owner`](vj-package-declaration-index-2026-10-11.md).
Source search found no query scheduler or authenticated interface-summary
types. The October startup measurements formerly cited here are unavailable
and are not retained as current attribution.

The unresolved design choice is whether reusable interface and body results
justify a query graph beyond the existing package session. Any implementation
must preserve complete body checking before user effects and reject stale
dependency identities; correctness and workload evidence must precede startup
claims.
