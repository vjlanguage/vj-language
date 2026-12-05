# Incremental frontend and product session ownership

Status: the October 2026 incremental frontend blueprint is not an implementation
contract. The ordinary C++ product session owns execution of an already checked
component program; this checkout has no incremental source-candidate admission or
cross-catalogue `PreparedSubmission` API.

## Current owners

- `SessionTypeCatalogue` prepares session-scoped checked type identities and
  commits them through an owner-bound lease: `engine/cpp/include/vj/session_type_catalogue.hpp`.
- `SessionAggregateLayouts` prepares aggregate layouts against that exact type
  lease and commits both catalogues together: `engine/cpp/include/vj/session_aggregate_layouts.hpp`.
- `ComponentProductSession` owns the checked program, job runtime, and product
  services. Its public operations execute or submit admitted functions and close
  the owner; they do not append frontend declarations or publish another checked
  source program: `engine/cpp/include/vj/component_product_session.hpp`.
- The ordinary CLI source and artifact routes reach the component product runner:
  `src/main.cpp` and `engine/cpp/src/cpp_product_runner.cpp`.

These owners do not establish atomic admission across declarations, types,
aggregate layouts, literals, host bindings, globals, code, and scheduler state.
The earlier proposal's broader session and REPL boundaries remain unimplemented.

The October blueprint and its dated progress entries referenced four acquisition
files absent from this checkout. Their historical design details are not current
source or qualification claims.
