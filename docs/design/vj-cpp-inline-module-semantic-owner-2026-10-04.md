# Inline module semantic ownership

Inline declarations are collected in the source-owned
[`SemanticDeclarationCatalogue`](../../include/vj/semantic_declaration_catalogue.hpp).
Entries retain canonical declarations, lexical scopes, signatures, and body-check
state; `complete()` requires all entries to have resolved signatures and checked
bodies. Checked source nominal origins are authenticated against that admitted
graph, including declarations inside export wrappers and inline modules.

The [source nominal ownership fixture](../../tests/doctest/engine/source_nominal_ownership_test.cpp)
checks wrapper/module ownership, same-shape impostor rejection, enum alternatives,
and cyclic containment rejection. This fixture establishes that admission boundary,
not whole-language inline-module coverage. The dated five-product acquisition
cited by the former report is absent from this checkout, so no product-count or
performance result is asserted here.
