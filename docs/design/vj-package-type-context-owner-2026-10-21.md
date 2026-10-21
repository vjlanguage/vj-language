# Package Type Context Ownership

The ordinary package compilation path has one type-identity owner:
`PackageCompilationSession::semantic_type_context()`. `VJModuleLoader` no
longer stores or transports a second `package_type_context` pointer.

The old loader field and the third argument of
`module_loader_attach_package_session` were compatibility transport for code
that had not migrated to the package owner accessor. They were removed from
the public loader structure and the only ordinary caller. Source hydration
still creates a private context when no package session exists; that fallback
is a standalone non-package loader context, not a package identity channel.

The invariant is that package-owned semantic analyzers either read the active
session context or fail to obtain one and create their own loader-local context
before analysis. Read-only loader views copy the session pointer only; they do
not copy a second type-context identity.

Acceptance evidence:

* `scripts/maintenance/vj_build.sh -Doptimize=ReleaseSafe test-component-product`
  passed on the current producer.
* Repository search finds no `package_type_context` field, transport, or
  caller in `src/`, `include/`, or `engine/cpp/`.
* The package owner and checked-product tests continue to exercise package
  admission, source-free execution, and type identity rejection.

No cache, selector, auth bypass, or alternate runtime path was introduced.
