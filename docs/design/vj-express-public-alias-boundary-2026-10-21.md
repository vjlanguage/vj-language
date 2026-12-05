# VJ Express public import alias

`semantic_pack_add_identity_import_aliases` maps `package/express/appServer.vj` to both `vj-express/appServer` and `express/appServer`, retaining the same canonical path. The package-resolution fixture asserts both aliases and preserves ambiguity as resolver fallback. Public type authorization resolves exported type metadata through `vj_type_find_public_impl`.

Owners: `src/module/module_semantic_pack.cpp`, `src/runtime/types.cpp`, `src/runtime/introspection.cpp`.

Coverage: `tests/doctest/module/package_resolution_session_test.cpp`; maintained import policy: `scripts/checks/product/check_vj_component_product_owner.py`.
