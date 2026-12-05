# Checked import dependency ownership

The current C++ loader resolves a checked imported symbol's definition owner
through `module_loader_resolve_imported_symbol_owner` in
`src/module/module.cpp`. Package compilation retains checked dependency owners
in `src/module/package_compilation.cpp`; dependency admission is validated by
`src/module/module_semantic_pack.cpp`.

The October 2026 startup attribution and comparison are historical. Their raw
acquisition files are absent, so the recorded timing change does not establish
a current performance gain. Use current source and product-session fixtures for
behavioral claims.
