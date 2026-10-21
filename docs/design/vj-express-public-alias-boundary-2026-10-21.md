# VJ Express Public Alias Boundary

Status: current source audit, 2026-10-21.

`vj-express/<module>` is a current public import spelling for the
Express-shaped package. It is not a second runtime selector or a compatibility
execution adapter. The semantic-pack owner maps the installed package identity
`package/express/<module>` to both its public `vj-express/<module>` spelling
and the shorter `express/<module>` spelling while preserving one canonical
resolved module path. Runtime type authorization also recognizes the public
alias for exports owned by the canonical package module.

Evidence for the boundary:

- `src/module/module_semantic_pack.cpp` resolves the alias to the canonical
  installed package path during checked-package selection.
- `src/runtime/introspection.cpp` documents and enforces public export
  authorization through the alias without creating another runtime owner.
- `src/runtime/vj_native_net.cpp` resolves the public `HttpError` export from
  the same package identity.
- Current Express examples, benchmarks, and VJ Blog product fixtures import
  this public spelling; removing it would change the source package contract.
- `scripts/checks/product/check_vj_component_product_owner.py` rejects the
  retired `vj-express` transport import in maintained HTTP fixtures while
  allowing the public package alias itself.

The alias remains a package-identity concern only. It must not select a legacy
backend, duplicate a scheduler, or bypass checked-program admission. Future
alias retirement requires a deliberate package-contract migration with fresh
cross-runtime correctness evidence.
